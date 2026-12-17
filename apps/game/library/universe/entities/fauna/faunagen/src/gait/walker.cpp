// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/gait/walker.h"
#include "library/universe/entities/fauna/faunagen/src/gait/reach.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace fauna {

namespace {
constexpr float PI = 3.14159265f;
constexpr float STILL = 0.03f;      // m/s: slower than this it stands
constexpr float GAIT_BLEND = 0.35f; // s: from one gait to the next
constexpr float HEIGHT_EASE = 14;   // 1/s: how fast hips and shoulders follow the ground
constexpr float REACH = 0.96f; // of a leg's length, the most a body asks of it
constexpr float CROUCH = 0.3f;  // of a leg's standing height, the most a body lowers itself to reach
constexpr float SHIFT = 0.25f;  // of how far its support is to one side, how far the body shifts over it
constexpr float SWAY_EASE = 6, ROLL_EASE = 10; // 1/s
constexpr float LEAD = 0.8f;    // radians: the most a landing foot leads a turn

float frac(float x);
float lerp(float a, float b, float t);
// `from` moved toward `to` round the cycle, by at most `most`.
float toward(float from, float to, float most);
v3f unit(v3f v);
// A rig's legs, by which end of the body they hold up.
struct Split
{
	std::vector<size_t> hind, front;
};
Split split(const Rig &rig);
} // namespace

Walker::Walker(Opts opts) :
	m_rig(opts.rig),
	m_hind{ split(opts.rig).hind, 0, 0, 0 },
	m_front{ split(opts.rig).front, 0, 0, 0 },
	m_carriage(carriage(opts.rig)),
	m_gait(opts.rig.gaits.front()),
	m_was(opts.rig.gaits.front()),
	m_offset(gaitRow(opts.rig.gaits.front()).offset),
	m_duty(gaitRow(opts.rig.gaits.front()).duty),
	m_feet(opts.rig.legs.size()),
	m_pose(opts.rig.bones.size())
{
	if (m_hind.legs.empty())
		throw std::invalid_argument("fauna: a walker's rig needs hind legs");
	for (End *end : { &m_hind, &m_front }) {
		for (size_t i : end->legs) {
			(m_rig.legs[i].side < 0 ? end->left : end->right) = int(i);
			end->z += m_rig.legs[i].joint.Z / float(end->legs.size());
			end->y = m_rig.legs[i].joint.Y;
			end->rest = m_rig.legs[i].rest;
		}
	}
	// a rig with no front legs has a front level with its hips, a spine's length ahead
	if (m_front.legs.empty())
		// (at least a tenth of its legs' length: an upright body's chest is about over its hips)
		m_front = End{ {}, -1, -1, m_hind.z + std::max(m_rig.chest.Z - m_rig.rump.Z, 0.1f * m_rig.hip), m_hind.y, m_hind.rest };
}

void Walker::reset()
{
	m_fresh = true;
	m_carriage->reset();
}

Walker::Readout Walker::readout() const
{
	return m_readout;
}

const Pose &Walker::step(const Step &s)
{
	const Rig &rig = m_rig;
	const float dt = std::clamp(s.dt, 0.0f, 0.1f);
	const v3f up(0, 1, 0), ahead(std::sin(s.heading), 0, std::cos(s.heading)), right(std::cos(s.heading), 0, -std::sin(s.heading));
	const v3f at(s.at.X, 0, s.at.Z), flat(s.velocity.X, 0, s.velocity.Z);
	const float hip = rig.hip;
	const float turning = m_fresh || dt <= 0 ? 0 : std::remainder(s.heading - m_heading, 2 * PI) / dt;
	m_heading = s.heading;
	// how fast its feet must go: its own speed, or turning on the spot, its ends' round the turn
	const float speed = std::max(flat.getLength(), std::fabs(turning) * 0.5f * std::max(m_front.z - m_hind.z, hip));
	const bool moving = speed > STILL;

	// The gait, and the cycle it's in. A stride is never longer than the legs can carry the body
	// through while a foot is down; past that the cadence quickens instead.
	const float froude = gait::froude(speed, hip);
	const Gait chosen = gait::choose(froude, m_gait, rig.gaits);
	if (chosen != m_gait) {
		m_was = m_gait;
		m_gait = chosen;
		m_blend = 0;
	}
	m_blend = std::min(1.0f, m_blend + dt / GAIT_BLEND);
	const GaitRow &now = gaitRow(m_gait), &was = gaitRow(m_was);
	for (size_t i = 0; i < m_offset.size(); i++)
		m_offset[i] = toward(m_offset[i], now.offset[i], dt * 2.5f);
	m_duty += std::clamp(now.duty - m_duty, -dt * 1.5f, dt * 1.5f);
	float sweep = 1e9f;
	for (const Leg &leg : rig.legs)
		sweep = std::min(sweep, 2 * std::sqrt(std::max(std::pow(leg.reach * 0.95f, 2.0f) - leg.rest * leg.rest - leg.out * leg.out, 0.0f)));
	const float stride = std::max(std::min(gait::stride(froude, hip), 0.85f * sweep / m_duty), 1e-3f);
	const float cadence = moving ? speed / stride : 0;
	const float before = m_phase;
	m_phase = frac(m_phase + cadence * dt);

	// The body rises and falls with its feet, pitches at a canter, crouches a little as it speeds up.
	const auto mix = [&](float GaitRow::*f) { return lerp(was.*f, now.*f, m_blend); };
	const float wave = lerp(-std::cos(2 * PI * was.beats * m_phase), -std::cos(2 * PI * now.beats * m_phase), m_blend);
	const float moved = std::min(1.0f, speed / gait::speed(0.3f, hip));
	const float bob = mix(&GaitRow::bob) * hip * moved * wave;
	const float rock = mix(&GaitRow::rock) * moved * std::sin(2 * PI * m_phase);
	const float crouch = 0.05f * hip * std::min(froude / 4, 1.0f);
	const float hindZ = m_hind.z, frontZ = m_front.z;
	const float half = (frontZ - hindZ) / 2;
	// where a leg stands under the body, were it at `body` facing `heading`
	const auto homeAt = [&](const Leg &leg, v3f body, float heading) {
		v3f p = body + v3f(std::cos(heading), 0, -std::sin(heading)) * (leg.joint.X + leg.side * leg.out) + v3f(std::sin(heading), 0, std::cos(heading)) * leg.joint.Z;
		p.Y = s.ground(p.X, p.Z) + (leg.joint.Y - leg.rest);
		return p;
	};
	const auto home = [&](const Leg &leg) { return homeAt(leg, at, s.heading); };
	// (a body with no front legs keeps its front as its hips have it)
	const auto groundUnder = [&](const End &end) {
		float sum = 0;
		for (size_t i : end.legs.empty() ? m_hind.legs : end.legs) {
			const v3f p = home(rig.legs[i]);
			sum += s.ground(p.X, p.Z);
		}
		return sum / float(end.legs.empty() ? m_hind.legs.size() : end.legs.size());
	};
	const float hindY = groundUnder(m_hind) + m_hind.y + bob - rock * half - crouch;
	const float frontY = groundUnder(m_front) + m_front.y + bob + rock * half - crouch;
	const float ease = m_fresh ? 1 : 1 - std::exp(-dt * HEIGHT_EASE);
	m_hind_y += (hindY - m_hind_y) * ease;
	m_front_y += (frontY - m_front_y) * ease;
	// Each girdle swings its reaching side's shoulder (or hip) forward, so the trunk bends away from the leg it carries
	// forward, toward the one planted behind (as a lizard's does: a reach is lengthened by it), and drops on the side whose foot is up; the body shifts
	// over the feet holding it up.
	const auto girdle = [&](const End &end, float &roll) {
		const End &e = end.left < 0 ? m_hind : end;
		const float ease = m_fresh ? 1 : 1 - std::exp(-dt * ROLL_EASE);
		const float up = float(!m_feet[size_t(e.right)].down) - float(!m_feet[size_t(e.left)].down);
		roll += (mix(&GaitRow::roll) * moved * up - roll) * ease;
		return Girdle{ -mix(&GaitRow::yaw) * rig.wave * moved * std::cos(2 * PI * (m_phase - m_offset[size_t(e.left)])), roll };
	};
	float support = 0;
	int holding = 0;
	for (const Footing &foot : m_feet)
		if (foot.down && !m_fresh) {
			support += (foot.at - at).dotProduct(right);
			holding++;
		}
	const float shift = holding > 0 && moving ? SHIFT * support / float(holding) : 0;
	m_sway += (shift - m_sway) * (m_fresh ? 1 : 1 - std::exp(-dt * SWAY_EASE));
	const v3f body = at + right * m_sway;

	BodyFrame f;
	f.right = right;
	f.length = (v3f(0, m_front.y, frontZ) - v3f(0, m_hind.y, hindZ)).getLength();
	f.hinds = girdle(m_hind, m_roll_hind);
	f.fronts = girdle(m_front, m_roll_front);
	f.rest_hind = v3f(0, m_hind.y, hindZ);
	f.rest_axis = unit(v3f(0, m_front.y - m_hind.y, frontZ - hindZ));
	f.rest_up = v3f(0, f.rest_axis.Z, -f.rest_axis.Y);
	const auto frame = [&] {
		f.hind = body + ahead * hindZ + up * m_hind_y;
		f.axis = unit(body + ahead * frontZ + up * m_front_y - f.hind);
		f.up = unit(f.axis.crossProduct(right));
	};
	frame();
	// Where a swinging foot lands, `t` into its swing: where the body will be over it halfway through its next
	// time down. (As it is this step: a small body moves a good share of its leg's length in one.)
	const float stanceTime = moving ? m_duty / cadence : 0;
	// (and if it's turning, turned as far as it will have: a foot lands along the curve, not off it)
	const auto landing = [&](const Leg &leg, const Footing &foot, float t) {
		const float later = std::max(foot.length - t, 0.0f) + stanceTime * 0.5f;
		return homeAt(leg, at + flat * later, s.heading + std::clamp(turning * later, -LEAD, LEAD));
	};
	// No higher than its legs reach its feet, where they are and where they're landing: going
	// downhill it crouches, as animals do, rather than stretch a leg past its length. Lowering one
	// end tilts the other's joint, so a few rounds.
	for (int round = 0; round < 4 && !m_fresh; round++) {
		float hind = 0, front = 0; // how far each end must come down
		for (size_t i = 0; i < rig.legs.size(); i++) {
			const Leg &leg = rig.legs[i];
			const v3f top = f.place(leg.joint);
			const Footing &foot = m_feet[i];
			for (const v3f &p : { foot.at, foot.down ? foot.at : landing(leg, foot, foot.t + dt) }) {
				const float across = std::hypot(p.X - top.X, p.Z - top.Z), most = leg.reach * REACH;
				if (foot.down && across > most * 0.9f && (p - top).dotProduct(ahead) < 0)
					continue; // left behind: it lifts this step, and isn't the body's to follow
				if (across > most * 0.98f)
					continue; // beyond any height's reach: crouching won't bring it closer
				const float over = top.Y - p.Y - std::sqrt(std::max(most * most - across * across, 0.0f));
				(leg.front ? front : hind) = std::max(leg.front ? front : hind, over);
			}
		}
		if (m_front.legs.empty())
			front = hind;
		if (hind <= 0 && front <= 0)
			break;
		// but never below a crouch: past it, the foot lands short instead
		m_hind_y = std::max(m_hind_y - std::max(hind, 0.0f), hindY - CROUCH * m_hind.rest);
		m_front_y = std::max(m_front_y - std::max(front, 0.0f), frontY - CROUCH * m_front.rest);
		frame();
	}

	// The spine: a curve from rump to chest, leaving each girdle along its line (so a girdle's swing bends it), arched
	// at a gallop and bent into a turn.
	const v3f rump = f.place(rig.rump), chest = f.place(rig.chest);
	const float spine = (chest - rump).getLength();
	const v3f bend = f.up * (rig.flex * mix(&GaitRow::flex) * spine * moved * std::sin(2 * PI * m_phase)) +
			right * (std::clamp(turning * 0.12f, -0.25f, 0.25f) * spine * 0.5f);
	const v3f c1 = rump + f.way(f.hinds) * (spine / 3) + bend * (2.0f / 3), c2 = chest - f.way(f.fronts) * (spine / 3) + bend * (2.0f / 3);
	const auto curve = [&](float t) {
		const float u = 1 - t;
		return rump * (u * u * u) + c1 * (3 * u * u * t) + c2 * (3 * u * t * t) + chest * (t * t * t);
	};
	// each section rolled as the girdles are, part way between them
	const auto side = [&](float t) { return turned(right, f.axis, -(f.hinds.roll + (f.fronts.roll - f.hinds.roll) * t)); };
	// (cut where its sections meet, by their lengths)
	float whole = 0, cut = 0;
	for (int b : rig.torso)
		whole += rig.bones[size_t(b)].length;
	for (int b : rig.torso) {
		const float from = cut / whole;
		cut += rig.bones[size_t(b)].length;
		m_pose[size_t(b)] = { curve(from), curve(cut / whole), side((from + cut / whole) / 2) };
	}

	// The feet. A foot down stays where it is; one lifts when its turn in the cycle comes (or the
	// body leaves it behind), and swings to where the body will be over it halfway through its
	// next time down.
	bool swinging = false;
	for (const Footing &foot : m_feet)
		swinging = swinging || !foot.down;
	m_readout.down.resize(rig.legs.size());
	for (size_t i = 0; i < rig.legs.size(); i++) {
		const Leg &leg = rig.legs[i];
		Footing &foot = m_feet[i];
		const v3f top = f.place(leg.joint), rest = home(leg);
		if (m_fresh)
			foot = Footing{ true, rest, rest, ahead, 0, 0, 0 };
		const float psi = frac(m_phase - m_offset[i]), was_psi = frac(before - m_offset[i]);
		if (foot.down) {
			const bool due = moving && psi >= m_duty && psi < m_duty + (1 - m_duty) * 0.5f &&
					(was_psi < m_duty || foot.down_for > 0.3f * stanceTime);
			const bool stretched = (top - foot.at).getLength() > leg.reach * REACH;
			v3f off = foot.at - rest;
			off.Y = 0;
			const bool settle = !moving && !swinging && off.getLength() > 0.12f * hip;
			if (due || stretched || settle) {
				foot.down = false;
				swinging = true;
				foot.from = foot.at;
				foot.t = 0;
				foot.length = moving ? std::clamp((1 - psi) / cadence, 0.08f, 0.7f) : 0.28f;
			} else
				foot.down_for += dt;
		}
		float swing = 0; // 0..1 of its swing, for the paw
		if (!foot.down) {
			foot.t += dt;
			const v3f to = landing(leg, foot, foot.t);
			swing = std::clamp(foot.t / foot.length, 0.0f, 1.0f);
			const float e = swing * swing * (3 - 2 * swing);
			foot.at = foot.from + (to - foot.from) * e;
			const float clear = std::min((moving ? mix(&GaitRow::lift) : 0.06f) * hip + 0.5f * std::fabs(to.Y - foot.from.Y), 0.3f * leg.rest);
			foot.at.Y += clear * std::sin(PI * swing);
			// a foot in the air goes no further than its leg reaches: on a steep way down it lands short
			// and lands only where it reaches: till then it keeps reaching as the body comes on
			const v3f out = foot.at - top;
			// (a hair past is in reach: a crouch lowers the body to just reach it, and rounding mustn't keep it in the air)
			const bool short_ = out.getLength() > leg.reach * REACH * 1.002f;
			if (short_)
				foot.at = top + out * (leg.reach * REACH / out.getLength());
			if (swing >= 1 && !short_) {
				foot.down = true;
				foot.down_for = 0;
				foot.facing = ahead;
			}
		}

		const LegPoints p = reach::leg(rig, leg, top, foot.at, f.axis, -f.up);
		m_pose[leg.upper] = { p.top, p.knee, right };
		m_pose[leg.lower] = { p.knee, p.hock, right };
		if (leg.meta >= 0)
			m_pose[leg.meta] = { p.hock, p.ankle, right };
		const Bone &paw = rig.bones[leg.paw];
		v3f toe;
		if (foot.down) {
			toe = foot.at + foot.facing * paw.length;
			toe.Y = s.ground(toe.X, toe.Z) + paw.to.half_tall;
		} else {
			const float droop = 0.3f + 0.9f * std::sin(PI * swing);
			toe = foot.at + (ahead * std::cos(droop) - up * std::sin(droop)) * paw.length;
		}
		m_pose[leg.paw] = { foot.at, foot.at + unit(toe - foot.at) * paw.length, right };
		m_readout.down[i] = foot.down;
	}

	// What it carries: its plan's
	const Carried carried{ dt, f, ahead, right, bob, froude, moved, m_phase, stride, now.beats, s.ground, s.strike };
	m_carriage->step(carried, m_pose);

	m_fresh = false;
	m_readout.gait = m_gait;
	m_readout.speed = speed;
	m_readout.froude = froude;
	m_readout.stride = stride;
	m_readout.cadence = cadence;
	return m_pose;
}

namespace {
float frac(float x)
{
	return x - std::floor(x);
}

float lerp(float a, float b, float t)
{
	return a + (b - a) * t;
}

float toward(float from, float to, float most)
{
	const float d = frac(to - from + 0.5f) - 0.5f;
	return frac(from + std::clamp(d, -most, most));
}

v3f unit(v3f v)
{
	const float l = v.getLength();
	return l > 1e-9f ? v / l : v3f(0, 1, 0);
}

Split split(const Rig &rig)
{
	Split out;
	for (size_t i = 0; i < rig.legs.size(); i++)
		(rig.legs[i].front ? out.front : out.hind).push_back(i);
	return out;
}

} // namespace

} // namespace fauna
