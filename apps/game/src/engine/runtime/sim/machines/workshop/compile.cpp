// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// compile: what physics sees of a machine (motion.h).
#include "src/engine/runtime/sim/machines/workshop/motion.h"

#include "src/engine/runtime/sim/machines/piece/machine.h"
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/platform/util/math/numeric.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>

namespace workshop {

namespace {

// Rolling resistance: what a wheel's axle costs it of its share of the
// weight at its radius (a cart wheel on a road, roughly).
constexpr float ROLLING = 0.02f;
// A hinged group is round if, every way out from its axle, it reaches at
// least this share of as far as it reaches any way.
constexpr float ROUND = 0.85f;
constexpr int ROUND_BINS = 32;

// The smooth cylinder a hinged group rolls as, if it's round about its axle.
// A wheel's tread's friction (sprint 74): its blocks' that reach its rim
// (within TREAD of its radius), by volume. A rubber rim on a wooden wheel
// grips as rubber does.
float treadGrip(const std::vector<physics::Box> &boxes, const physics::Round &round)
{
	constexpr float TREAD = 2.f / 16; // nodes
	const int k = round.axis.X != 0 ? 0 : round.axis.Y != 0 ? 1 : 2, u = (k + 1) % 3, v = (k + 2) % 3;
	float rubs = 0, volume = 0;
	for (const physics::Box &b : boxes) {
		// its corner furthest from the axle
		const float du = std::max(std::fabs(b.box.MinEdge[u] - round.centre[u]), std::fabs(b.box.MaxEdge[u] - round.centre[u]));
		const float dv = std::max(std::fabs(b.box.MinEdge[v] - round.centre[v]), std::fabs(b.box.MaxEdge[v] - round.centre[v]));
		if (std::sqrt(du * du + dv * dv) < round.radius - TREAD)
			continue;
		const v3f e = b.box.getExtent();
		rubs += e.X * e.Y * e.Z * b.friction;
		volume += e.X * e.Y * e.Z;
	}
	return volume > 0 ? rubs / volume : physics::Wheel::GRIP;
}

std::optional<physics::Round> roundAbout(const std::vector<physics::Box> &boxes, v3f anchor, v3f axis)
{
	const int k = axis.X != 0 ? 0 : axis.Y != 0 ? 1 : 2, u = (k + 1) % 3, v = (k + 2) % 3;
	float reach[ROUND_BINS] = {};
	float lo = std::numeric_limits<float>::infinity(), hi = -lo;
	for (const physics::Box &b : boxes) {
		lo = std::min(lo, b.box.MinEdge[k]);
		hi = std::max(hi, b.box.MaxEdge[k]);
		const float u0 = b.box.MinEdge[u] - anchor[u], u1 = b.box.MaxEdge[u] - anchor[u];
		const float v0 = b.box.MinEdge[v] - anchor[v], v1 = b.box.MaxEdge[v] - anchor[v];
		for (int i = 0; i < ROUND_BINS; i++) {
			// how far a ray out from the axle this way is still in the box
			const float a = (i + 0.5f) * 2 * core::PI / ROUND_BINS;
			const float d[2] = { std::cos(a), std::sin(a) }, from[2] = { u0, v0 }, to[2] = { u1, v1 };
			float in = -std::numeric_limits<float>::infinity(), out = -in;
			bool miss = false;
			for (int j = 0; j < 2; j++) {
				if (std::fabs(d[j]) < 1e-6f) {
					miss |= from[j] > 0 || to[j] < 0;
					continue;
				}
				const float t1 = from[j] / d[j], t2 = to[j] / d[j];
				in = std::max(in, std::min(t1, t2));
				out = std::min(out, std::max(t1, t2));
			}
			if (!miss && out >= std::max(in, 0.f))
				reach[i] = std::max(reach[i], out);
		}
	}
	float least = reach[0], most = reach[0], sum = 0;
	for (float r : reach) {
		least = std::min(least, r);
		most = std::max(most, r);
		sum += r;
	}
	if (!(least > 0) || least < ROUND * most)
		return std::nullopt;
	v3f centre = anchor;
	centre[k] = (lo + hi) / 2;
	return physics::Round{ centre, axis, sum / ROUND_BINS, (hi - lo) / 2 };
}

// What a catalogue part came to: its mass, and where it is if it's a propeller.
struct Fitted
{
	float mass;
	std::optional<aabb3f> propeller; // nodes, the machine's
	std::optional<std::pair<aabb3f, float>> jet; // where, and its thrust (N)
};

// A catalogue part's boxes on its body, and what it does (its engine; on the root, its seat).
Fitted fitPart(const ItemDefinition &def, const piece::Pose &pose, bool root, physics::Body &body, physics::Assembly &a)
{
	std::optional<aabb3f> whole;
	// sixteenths from the part's corner to nodes from the machine's centre
	const auto at = [&](v3f p) { return pose.apply(p) / 16.f - v3f(0.5f); };
	for (const parts::Box &b : parts::boxes(*def.part, *def.voxels)) {
		aabb3f box(at(b.box.MinEdge));
		box.addInternalPoint(at(b.box.MaxEdge));
		body.boxes.push_back({ box, b.density, b.friction });
		if (!whole)
			whole = box;
		whole->addInternalBox(box);
	}
	if (const auto &engine = def.part->engine) {
		a.rpm = a.power > 0 ? std::min(a.rpm, engine->rpm) : engine->rpm;
		if (a.power == 0) { // (several: the first one's gearbox)
			a.gears = engine->gears;
			a.slip = engine->slip;
		}
		a.power += engine->power;
	}
	if (root && def.part->seat && !a.seat) {
		v3f facing = pose.apply(v3f(0, 0, 1)) - pose.apply(v3f(0));
		facing.Y = 0;
		if (facing.getLengthSQ() >= 0.5f) {
			a.seat = at(*def.part->seat);
			a.facing = facing.normalize();
		}
	}
	return { def.part->mass, def.part->propeller ? whole : std::nullopt,
		def.part->jet && whole ? std::optional(std::pair{ *whole, *def.part->jet }) : std::nullopt };
}

// A control joint's hinge (sprint 143): `surface` the body it turns, `on` what it's hinged to.
// Its degrees are the back edge's down (a fin's: to the right) at full stick, whichever way
// round it was built; the physics takes radians right-handed about its axis.
physics::Hinge controlHinge(const physics::Assembly &a, size_t on, size_t surface, v3f anchor, v3f axis, float friction,
		const piece::Control &c)
{
	// where its middle is from the hinge: its back edge's way
	v3f middle(0);
	float kg = 0;
	for (const physics::Box &b : a.bodies[surface].boxes) {
		const float m = b.box.getVolume() * b.density;
		middle += b.box.getCenter() * m;
		kg += m;
	}
	const v3f out = middle / std::max(kg, 1e-6f) - anchor;
	// which way it moves turned right-handed about its axis, and which way's its right
	const v3f moves = axis.crossProduct(out), up(0, 1, 0), right = up.crossProduct(a.facing);
	const bool level = std::fabs(moves.dotProduct(up)) >= std::fabs(moves.dotProduct(right));
	const bool along = level ? moves.dotProduct(up) < 0 : moves.dotProduct(right) > 0;
	const float travel = c.degrees * core::DEGTORAD * (along ? 1 : -1);
	return { on, surface, anchor, axis, friction, 0, physics::Control{ physics::Stick(c.by), travel } };
}

} // namespace

physics::Assembly compile(const piece::Machine &m, const Materials &materials, IGameDef *gamedef)
{
	const NodeDefManager *ndef = gamedef->ndef();
	physics::Assembly a;
	// ahead, with no seat to say: what the air takes as its front (sprint 103)
	a.facing = v3f::from(m.front());
	const std::vector<std::vector<u64>> groups = m.rigid();
	// a small thing's boxes are scaled, and only its boxes (sprint 130)
	const float scale = m.scale();
	if (scale != 1 && groups.size() > 1)
		throw std::runtime_error("a small thing can't have moving joints yet");
	std::map<u64, size_t> group_of;
	float mass = 0;
	std::vector<std::pair<size_t, aabb3f>> propellers; // by body, where
	struct Jetted { size_t body; aabb3f box; float thrust; };
	std::vector<Jetted> jets;
	for (size_t gi = 0; gi < groups.size(); gi++) {
		physics::Body body;
		for (u64 id : groups[gi]) {
			group_of[id] = gi;
			const piece::Machine::Part &p = *m.part(id);
			const core::matrix4 at = p.pose.matrix();
			std::vector<aabb3f> boxes;
			if (!p.object.form().empty()) {
				const Fitted f = fitPart(gamedef->idef()->get(p.object.form()), p.pose, gi == 0, body, a);
				mass += f.mass;
				if (f.propeller)
					propellers.push_back({ a.bodies.size(), *f.propeller });
				if (f.jet)
					jets.push_back({ a.bodies.size(), f.jet->first, f.jet->second });
				continue;
			}
			p.object.built().each([&](v3s16 n, MapNode node, const shape::Shape *s) {
				const Material *mat = materials.get(node.getContent());
				if (!mat)
					throw std::runtime_error(ndef->get(node).name + " has no physics material");
				// what it does (sprint 69): the root's first seat is where its
				// driver sits (on its top), facing its front (sprint 73: its
				// facedir); every engine drives the driven wheels
				v3f facing = at.rotateAndScaleVect(v3f::from(facing2(node.getParam2())));
				facing.Y = 0;
				// (sprint 80: a seat facing up or down is somewhere to sit, not to drive
				// from; it used to stop the whole machine moving)
				if (mat->role == Role::Seat && gi == 0 && !a.seat && facing.getLengthSQ() >= 0.5f) {
					v3f top = intToFloat(n, BS) + v3f(0, BS / 2, 0);
					at.transformVect(top);
					a.seat = top / BS;
					a.facing = facing.normalize();
				} else if (mat->role == Role::Motor) {
					// their power together, turning as fast as the slowest
					a.rpm = a.power > 0 ? std::min(a.rpm, mat->rpm) : mat->rpm;
					a.power += mat->power;
				}
				boxes.clear();
				if (s)
					s->boxes(boxes);
				else
					boxes.push_back(aabb3f(v3f(-BS / 2), v3f(BS / 2)));
				for (aabb3f b : boxes) {
					b.MinEdge += intToFloat(n, BS);
					b.MaxEdge += intToFloat(n, BS);
					at.transformBoxEx(b);
					b.MinEdge *= scale / BS;
					b.MaxEdge *= scale / BS;
					body.boxes.push_back({ b, mat->density, mat->friction });
					mass += b.getVolume() * mat->density;
				}
			});
		}
		// a small thing's one box, of its weight (sprint 130): hundreds of 8 mm
		// boxes each, with stones on every chunk, is more than it's worth to bump them
		if (scale != 1 && !body.boxes.empty()) {
			aabb3f whole = body.boxes[0].box;
			float kg = 0;
			for (const physics::Box &b : body.boxes) {
				whole.addInternalBox(b.box);
				kg += b.box.getVolume() * b.density;
			}
			const float friction = body.boxes[0].friction;
			body.boxes.clear();
			body.boxes.push_back({ whole, kg / whole.getVolume(), friction });
		}
		// what it collides as, if it says (sprint 156: a felled tree's wood and leaves, a few capsules where its
		// blocks would be hundreds of boxes catching on the ground's edges); its blocks still weigh it
		if (gi == 0)
			for (const piece::Machine::Rod &r : m.rods())
				body.rods.push_back({ r.a * scale, r.b * scale, r.radius * scale, r.density });
		// a group of nothing built (all ghost) is nothing to move: it's left out
		if (body.boxes.empty()) {
			if (gi == 0)
				throw std::runtime_error("nothing of it is built");
			continue;
		}
		a.bodies.push_back(std::move(body));
	}
	// bodies left out shift the rest down
	std::vector<std::optional<size_t>> body_of(groups.size());
	for (size_t gi = 0, b = 0; gi < groups.size(); gi++) {
		bool built = false;
		for (u64 id : groups[gi])
			built |= !m.part(id)->object.built().empty();
		if (built)
			body_of[gi] = b++;
	}
	// the hubs on springs (sprint 75; a body of their own, sprint 76): a
	// wheel turning on one rides it. Off the root, the hub's the body that
	// isn't; between two others, the part with fewer joints (its spring and
	// its wheel), or the one made on it
	std::map<u64, size_t> joints;
	for (const piece::Machine::Link &l : m.links()) {
		joints[l.a]++;
		joints[l.b]++;
	}
	std::map<size_t, piece::Spring> hubs; // by body
	for (const piece::Machine::Link &l : m.links()) {
		if (!piece::JOINTS[size_t(l.joint)].sprung)
			continue;
		const std::optional<size_t> ba = body_of[group_of.at(l.a)], bb = body_of[group_of.at(l.b)];
		if (!ba || !bb || *ba == *bb)
			continue;
		const size_t hub = *ba == 0 ? *bb : *bb == 0 ? *ba : joints[l.a] < joints[l.b] ? *ba : *bb;
		hubs[hub] = l.spring;
	}
	std::map<size_t, size_t> hub_of; // a wheel's body to its hub's
	size_t hinges = 0;
	for (const piece::Machine::Link &l : m.links())
		hinges += piece::JOINTS[size_t(l.joint)].turns && group_of.at(l.a) != group_of.at(l.b);
	for (const piece::Machine::Link &l : m.links()) {
		if (!piece::JOINTS[size_t(l.joint)].turns)
			continue;
		const std::optional<size_t> ba = body_of[group_of.at(l.a)], bb = body_of[group_of.at(l.b)];
		if (!ba || !bb || *ba == *bb)
			continue;
		// sixteenths from the grid's corner (node (0, 0, 0)'s least) to nodes from its centre
		const v3f anchor = l.anchor / 16.f - v3f(0.5f);
		const v3f axis = v3f::from(l.axis);
		// the part that turns is the one that isn't the machine's root (or a hub)
		const bool on_hub = hubs.count(*ba) || hubs.count(*bb);
		const size_t turns = hubs.count(*ba) ? *bb : hubs.count(*bb) ? *ba : *bb != 0 ? *bb : *ba;
		physics::Body &turning = a.bodies[turns];
		if (!turning.round)
			turning.round = roundAbout(turning.boxes, anchor, axis);
		const float radius = turning.round ? turning.round->radius : 0.5f;
		const float friction = ROLLING * mass / hinges * SURFACE_G * radius;
		const float limit = piece::JOINTS[size_t(l.joint)].limit * core::DEGTORAD;
		// a round part turning freely on a level axle off the root (or a hub
		// on it) is a wheel (sprint 66), if it's on the first wheel's axis
		if (l.joint == piece::Joint::Control) {
			a.hinges.push_back(controlHinge(a, turns == *ba ? *bb : *ba, turns, anchor, axis, friction, l.control));
			continue;
		}
		const bool wheel = turning.round && limit == 0 && (*ba == 0 || *bb == 0 || on_hub) && axis.Y == 0
				&& (a.wheels.empty() || std::fabs(a.wheels[0].axis.dotProduct(axis)) > 0.99f);
		if (wheel) {
			physics::Wheel w{ turns, turning.round->centre, axis, turning.round->radius, turning.round->half_width, friction,
				piece::JOINTS[size_t(l.joint)].steers, piece::JOINTS[size_t(l.joint)].driven,
				treadGrip(turning.boxes, *turning.round) };
			// on a hub (sprint 75), its spring's: sagged where it's built
			if (on_hub) {
				const size_t hub = turns == *bb ? *ba : *bb;
				const piece::Spring &spring = hubs.at(hub);
				w.travel = piece::TRAVELS[spring.travel].value;
				const float hz = piece::FIRMNESSES[spring.firmness].value;
				w.sag = SURFACE_G / (4 * core::PI * core::PI * hz * hz); // ω² = g / sag
				hub_of[turns] = hub;
			}
			a.wheels.push_back(w);
		}
		else
			a.hinges.push_back({ *ba, *bb, anchor, axis, friction, limit });
	}
	// a wheel something else hangs off by a hinge turns as a hinge, not a
	// wheel (its body follows its wheel: nothing can hang off that)
	for (auto w = a.wheels.begin(); w != a.wheels.end();) {
		const bool hung = std::any_of(a.hinges.begin(), a.hinges.end(),
				[&](const physics::Hinge &h) { return h.a == w->body || h.b == w->body; });
		if (!hung) {
			++w;
			continue;
		}
		const physics::Body &b = a.bodies[w->body];
		const auto hub = hub_of.find(w->body);
		a.hinges.push_back({ hub != hub_of.end() ? hub->second : 0, w->body, b.round->centre, w->axis, w->friction, 0 });
		w = a.wheels.erase(w);
	}
	// its propellers (sprint 143) pull ahead, as wide as they reach across it
	for (const auto &[body, box] : propellers) {
		const v3f e = box.getExtent();
		float across = 0;
		for (int k = 0; k < 3; k++)
			if (std::fabs(a.facing[k]) < 0.5f)
				across = std::max(across, e[k]);
		a.propellers.push_back({ body, box.getCenter(), a.facing, across / 2 });
	}
	// its jets (sprint 144) push ahead, through their middles
	for (const Jetted &j : jets)
		a.jets.push_back({ j.body, j.box.getCenter(), a.facing, j.thrust });
	// each hub, and the wheel that turns on it (if one does)
	for (const auto &[body, spring] : hubs) {
		physics::Hub h{ body, std::nullopt };
		for (size_t i = 0; i < a.wheels.size(); i++)
			if (const auto it = hub_of.find(a.wheels[i].body); it != hub_of.end() && it->second == body)
				h.wheel = i;
		a.hubs.push_back(h);
	}
	return a;
}

} // namespace workshop
