// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/gait/flyer.h"
#include "library/universe/entities/fauna/faunagen/src/gait/gait.h"
#include "library/universe/entities/fauna/faunagen/src/gait/reach.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace fauna {

namespace {
constexpr float PI = 3.14159265f;
constexpr float STROKE = 1.0f;    // radians: a full beat's sweep each way from level
constexpr float LAG = 0.5f;       // radians of the beat: how far a wing's hand trails its arm
constexpr float DIHEDRAL = 0.1f;  // radians: its wings held a little up, gliding
constexpr float POWER_EASE = 4, BANK_EASE = 3, TUCK_EASE = 3, ACCEL_EASE = 6; // 1/s
constexpr float LEVEL = 0.35f;    // of its power, what flying level takes
constexpr float FLARE_NEAR = 4;   // of its hips' height: how near the ground it flares, coming down slow

float frac(float x);
v3f unit(v3f v);
float ease(float dt, float rate);
} // namespace

const char *flyingId(Flying f)
{
	constexpr const char *IDS[] = { "flap", "glide", "flare" };
	return IDS[size_t(f)];
}

float Flyer::glide(const Rig &rig)
{
	return 3 * std::sqrt(GRAVITY * (rig.chest - rig.rump).getLength());
}

float Flyer::beat(float kg)
{
	return 3.98f * std::pow(std::max(kg, 1e-3f), -0.27f);
}

Flyer::Flyer(Opts opts) : m_rig(opts.rig), m_carriage(carriage(opts.rig)), m_pose(opts.rig.bones.size())
{
	if (opts.rig.wings.empty() || opts.rig.legs.empty())
		throw std::invalid_argument("fauna: a flyer's rig needs wings and legs");
}

void Flyer::reset()
{
	m_fresh = true;
	m_carriage->reset();
}

const Pose &Flyer::step(const Step &s)
{
	const Rig &rig = m_rig;
	const float dt = std::clamp(s.dt, 0.0f, 0.1f);
	const v3f up(0, 1, 0), v = s.velocity;
	const float horiz = std::hypot(v.X, v.Z), speed = v.getLength(), vg = glide(rig);
	const float turning = m_fresh || dt <= 0 ? 0 : std::remainder(s.heading - m_heading, 2 * PI) / dt;
	m_heading = s.heading;
	if (!m_fresh && dt > 0)
		m_accel += ((speed - m_speed) / dt - m_accel) * ease(dt, ACCEL_EASE);
	m_speed = speed;
	const Leg &lead = rig.legs.front();
	const float above = s.at.Y - s.ground(s.at.X, s.at.Z) - lead.joint.Y; // its hips over where they'd stand

	// How hard it beats: holding its height at all (only coming down does it glide), more climbing, slower than it
	// glides, speeding up; flaring to land, hard.
	const bool flare = above < FLARE_NEAR * rig.hip && v.Y <= 0.05f && horiz < vg;
	float need = std::clamp(LEVEL + v.Y / (0.25f * vg) + 1.2f * std::max(vg - horiz, 0.0f) / vg + m_accel / (0.4f * GRAVITY), 0.0f, 1.0f);
	if (flare)
		need = std::max(need, 0.7f);
	m_power = m_fresh ? need : m_power + (need - m_power) * ease(dt, POWER_EASE);
	const float hz = beat(rig.mass);
	m_phase = frac(m_phase + hz * dt);
	const float bank = std::clamp(std::atan(horiz * turning / GRAVITY), -1.0f, 1.0f);
	m_bank = m_fresh ? bank : m_bank + (bank - m_bank) * ease(dt, BANK_EASE);

	// The body: along its path, nose up the slower it goes under power and as it flares, banked into a turn.
	const float path = std::clamp(std::atan2(v.Y, std::max(horiz, 0.01f)), -0.6f, 0.6f);
	const float pitch = path + 0.6f * m_power * (1 - std::min(horiz / vg, 1.0f)) + (flare ? 0.5f : 0.0f);
	const v3f ahead(std::sin(s.heading), 0, std::cos(s.heading)), level(std::cos(s.heading), 0, -std::sin(s.heading));
	BodyFrame f;
	f.axis = ahead * std::cos(pitch) + up * std::sin(pitch);
	f.right = turned(level, f.axis, -m_bank);
	f.up = unit(f.axis.crossProduct(f.right));
	float hindZ = 0;
	for (const Leg &leg : rig.legs)
		hindZ += leg.joint.Z / float(rig.legs.size());
	f.rest_hind = v3f(0, lead.joint.Y, hindZ);
	f.rest_axis = v3f(0, 0, 1);
	f.rest_up = up;
	f.hind = s.at;
	f.length = std::max(rig.chest.Z - hindZ, 1e-3f);

	// the torso straight from rump to chest
	const v3f rump = f.place(rig.rump), chest = f.place(rig.chest);
	float whole = 0, cut = 0;
	for (int b : rig.torso)
		whole += rig.bones[size_t(b)].length;
	for (int b : rig.torso) {
		const float from = cut / whole;
		cut += rig.bones[size_t(b)].length;
		m_pose[size_t(b)] = { rump + (chest - rump) * from, rump + (chest - rump) * (cut / whole), f.right };
	}
	// its neck, head and tail as it carries them; its wings, below
	const Carried carried{ dt, f, ahead, f.right, 0, 0, 0, 0, 0, 0, s.ground, 0 };
	m_carriage->step(carried, m_pose);

	// The wings: beating down and forward, then up partly folded (the hand trailing); held out gliding, swept back the
	// faster it goes.
	const float stroke = m_power * STROKE;
	const float arm = DIHEDRAL + stroke * std::cos(2 * PI * m_phase), hand = DIHEDRAL + stroke * std::cos(2 * PI * m_phase - LAG);
	const float fold = m_power * std::max(0.0f, -std::sin(2 * PI * m_phase));
	const float sweep = std::clamp((horiz - vg) / vg, 0.0f, 0.6f) * (1 - m_power);
	for (const Wing &w : rig.wings) {
		const v3f out = f.right * w.side;
		const auto spread = [&](float angle) { return out * std::cos(angle) + f.up * std::sin(angle); };
		const v3f shoulder = f.place(w.joint);
		const v3f d1 = unit(spread(arm) - f.axis * (0.25f + 0.5f * fold + 0.3f * sweep));
		const v3f d2 = unit(spread(arm) * (1 - 0.7f * fold) + f.axis * (0.1f + 0.4f * fold - 0.2f * sweep));
		const v3f d3 = unit(spread(hand) * (1 - 0.5f * fold) - f.axis * (0.35f + 1.3f * fold + 0.6f * sweep));
		const v3f elbow = shoulder + d1 * rig.bones[size_t(w.arm)].length;
		const v3f wrist = elbow + d2 * rig.bones[size_t(w.fore)].length;
		// (each a slab lying in the wing's plane: thin across it, its chord along the body)
		m_pose[size_t(w.arm)] = { shoulder, elbow, unit(f.axis.crossProduct(d1)) };
		m_pose[size_t(w.fore)] = { elbow, wrist, unit(f.axis.crossProduct(d2)) };
		m_pose[size_t(w.hand)] = { wrist, wrist + d3 * rig.bones[size_t(w.hand)].length, unit(f.axis.crossProduct(d3)) };
	}

	// The legs: on the ground while it reaches it (pushing off, touching down); otherwise down and forward near the
	// ground or flaring, tucked up behind it higher up.
	const float tuck = flare || above < 2 * rig.hip ? 0.0f : 1.0f;
	m_tuck = m_fresh ? tuck : m_tuck + (tuck - m_tuck) * ease(dt, TUCK_EASE);
	for (const Leg &leg : rig.legs) {
		const v3f top = f.place(leg.joint);
		const v3f under(top.X, s.ground(top.X, top.Z) + (leg.joint.Y - leg.rest), top.Z);
		const bool standing = (under - top).getLength() < leg.reach * 0.97f;
		const v3f hang = top - f.up * (leg.rest * 0.9f) + f.axis * (leg.rest * 0.25f);
		const v3f tucked = top - f.axis * (leg.reach * 0.75f) - f.up * (leg.rest * 0.2f);
		const v3f ankle = standing ? under : hang + (tucked - hang) * m_tuck;
		const LegPoints p = reach::leg(rig, leg, top, ankle, f.axis, -f.up);
		m_pose[size_t(leg.upper)] = { p.top, p.knee, f.right };
		m_pose[size_t(leg.lower)] = { p.knee, p.hock, f.right };
		if (leg.meta >= 0)
			m_pose[size_t(leg.meta)] = { p.hock, p.ankle, f.right };
		const v3f toes = standing ? ahead : unit(-f.up * (1 - m_tuck) - f.axis * m_tuck + f.axis * 0.3f);
		m_pose[size_t(leg.paw)] = { ankle, ankle + toes * rig.bones[size_t(leg.paw)].length, f.right };
	}

	m_fresh = false;
	m_readout = Readout{ flare ? Flying::Flare : m_power > 0.15f ? Flying::Flap : Flying::Glide, hz, m_power, m_bank, speed };
	return m_pose;
}

namespace {
float frac(float x)
{
	return x - std::floor(x);
}

v3f unit(v3f v)
{
	const float l = v.getLength();
	return l > 1e-9f ? v / l : v3f(0, 1, 0);
}

float ease(float dt, float rate)
{
	return 1 - std::exp(-dt * rate);
}
} // namespace

} // namespace fauna
