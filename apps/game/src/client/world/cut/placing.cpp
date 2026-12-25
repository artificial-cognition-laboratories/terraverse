// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Cutting's placing half (cutting.h): where a block placed by parts would go, lined up with what's built, and
// asking the server for it. Carving is cutting.cpp.

#include "src/client/world/cut/cutting.h"
#include "src/engine/runtime/game/cut/blocks.h"
#include "src/client/world/cut/cutting_detail.h"

#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/content/nodemetadata.h"
#include "library/universe/form/cut/cut.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include "src/engine/runtime/state/map/map.h"
#include "library/platform/trace/trace.h"
#include <algorithm>
#include <map>
#include <cmath>

namespace cut {

using namespace detail;

namespace {
constexpr s32 GAP = 24; // sixteenths: how near something placed must be, each side, to place between them
constexpr f32 RANGE = 4.0f * BS;  // how far out a block's placed by parts
constexpr int DROP = 8;           // blocks: how far down from there the ground's looked for
} // namespace

void Cutting::look(const core::line3d<f32> &ray, Mode mode)
{
	// no further than a block's placed by parts
	m_ray = ray;
	if (ray.getLength() > RANGE)
		m_ray.end = ray.start + ray.getVector().normalize() * RANGE;
	m_mode = mode;
	// the level they stand at, to the quarter: where the grid's rows start
	const LocalPlayer *player = m_opts.client->getEnv().getLocalPlayer();
	if (player && player->touching_ground) {
		const s32 feet = (s32)std::lround((player->getPosition().Y / BS + 0.5f) * shape::STEPS / blocks::QUARTER) * blocks::QUARTER;
		m_level = (s16)(((feet % shape::STEPS) + shape::STEPS) % shape::STEPS);
	}
}

s32 Cutting::riseAt(const Aim &aim, s32 part) const
{
	// what's built where they aim lines up with itself; else their feet's level
	const v3s32 c = record::world(aim.node, aim.cell);
	if (const std::optional<record::Member> m = record::at(near(peel::Box{ c, c }), c))
		return ((m->box.min.Y % part) + part) % part;
	return m_level % part;
}

bool Cutting::place(const PointedThing &pointed) const
{
	const std::optional<Laying> l = laying(pointed);
	if (!l)
		return false;
	Json::Value payload;
	payload["at"] = list(l->box.min);
	payload["axes"] = list(v3s32(l->axes[0], l->axes[1], l->axes[2]));
	payload["part"] = held()["part"];
	send(m_opts.client, "cut.place", payload);
	if (l->fits)
		predict(*l);
	return true;
}

void Cutting::predict(const Laying &l) const
{
	TF_ZONE("Cutting: place predicted");
	Client *client = m_opts.client;
	Map &map = client->getEnv().getMap();
	const NodeDefManager *ndef = client->ndef();
	content_t block;
	if (!ndef->getId(held()["block"].asString(), block))
		return;
	const u8 param2 = ndef->get(block).rotates ? peel::facedir(l.axes[0]) : 0;
	// every block it goes into worked out first, as the server does (cut/placing.cpp), then written
	std::vector<std::pair<v3s16, shape::Shape>> writes;
	for (const v3s16 &p : record::blocks(l.box)) {
		bool valid;
		const MapNode n = map.getNode(p, &valid);
		if (!valid)
			return;
		const shape::Shape *was = map.getShape(p);
		const blocks::Room room = blocks::room({ .features = ndef->get(n), .content = n.getContent(), .shape = was,
			.built = !map.getPlaced(p).empty() }, block);
		const std::optional<shape::Shape> s = blocks::laid(was, room, p, l.box);
		if (!s)
			return;
		writes.push_back({ p, *s });
	}
	if (!writes.empty())
		client->editLatency().predicted(writes.front().first); // (before the mesh it asks for: edit_latency.h)
	// node and shape both written before any mesh is asked for (a mesh made between them would show it whole)
	std::map<v3s16, MapBlock *> relit;
	for (const auto &[p, s] : writes) {
		if (map.getNode(p).getContent() != block)
			map.addNodeAndUpdate(p, MapNode(block, 0, param2), relit, true);
		map.setShape(p, s); // (whole: none kept)
		client->groundChanged(p);
	}
	for (const auto &[b, _] : relit)
		client->addUpdateMeshTask(b, false, true);
}

std::optional<Cutting::Laying> Cutting::laying(const PointedThing &pointed) const
{
	LocalPlayer *player = m_opts.client->getEnv().getLocalPlayer();
	const Json::Value &m = held();
	if (!player || !m.isObject())
		return std::nullopt;
	// the way they face, to the nearest quarter, is forward; across it is the side
	const float yaw = player->getYaw() * core::DEGTORAD;
	const int forward = std::abs(std::sin(yaw)) > std::abs(std::cos(yaw)) ? 0 : 2;
	const peel::Size size{ (s16)m["along"].asInt(), (s16)m["across"].asInt(), (s16)m["in"].asInt() };
	const std::optional<Aim> a = placingAim(pointed);
	if (!a)
		return std::nullopt;
	const int world[3] = { 2 - forward, 1, forward }; // SIDE, UP, FORWARD
	std::array<int, 3> axes; // along, across, in
	for (int part = 0; part < 3; part++)
		for (int v = 0; v < 3; v++)
			if (VIEW[v] == part)
				axes[part] = world[v];
	peel::Box box = peel::lay(a->node, a->face, a->cell, peel::dims(size, axes), m_mode == Mode::Free);
	const int normal = a->face.X ? 0 : a->face.Y ? 1 : 2;
	if (a->between) {
		// in line with the two it's between, along the way they look
		const s32 middle = (normal == 0 ? a->between->X : normal == 1 ? a->between->Y : a->between->Z) / 4;
		const s32 shift = middle - ((normal == 0 ? box.min.X + box.max.X : normal == 1 ? box.min.Y + box.max.Y : box.min.Z + box.max.Z) / 2);
		(normal == 0 ? box.min.X : normal == 1 ? box.min.Y : box.min.Z) += shift;
		(normal == 0 ? box.max.X : normal == 1 ? box.max.Y : box.max.Z) += shift;
	}
	// by parts: on their own grid, across the face it's put on (off it, it stands on the face); its rows, up, from
	// what's built there or their feet (sprint 202)
	const s32 part = m["part"].asInt();
	const s32 rise = riseAt(*a, part);
	for (int axis = 0; axis < 3; axis++) {
		if (axis == normal)
			continue;
		s32 &lo = axis == 0 ? box.min.X : axis == 1 ? box.min.Y : box.min.Z;
		s32 &hi = axis == 0 ? box.max.X : axis == 1 ? box.max.Y : box.max.Z;
		const s32 to = blocks::onGrid(lo + part / 2, part, axis == 1 ? rise : 0);
		hi += to - lo;
		lo = to;
	}
	// on ground it can't go into (smoothed ground, its surface under its block's top: a block holds one
	// material), it stands on that block's top, as a block placed whole does
	if (a->face.Y == 1) {
		Map &map = m_opts.client->getEnv().getMap();
		const v3s16 under = blockAt(box.min);
		bool valid;
		const MapNode n = map.getNode(under, &valid);
		if (valid && !m_opts.client->ndef()->get(n).buildable_to && !map.getShape(under)) {
			const s32 lift = (under.Y + 1) * shape::STEPS - box.min.Y;
			box.min.Y += lift;
			box.max.Y += lift;
		}
	}
	if (a->between) // longer than the gap: on their faces, not through them
		box = snap::clear(box, near(box), a->face);

	return Laying{ *a, axes, box, fits(box) };
}

bool Cutting::fits(const peel::Box &box) const
{
	// open blocks, its own kind with room, or cut ground it'll take (blocks.h)
	Map &map = m_opts.client->getEnv().getMap();
	const NodeDefManager *ndef = m_opts.client->ndef();
	const content_t placing = ndef->getId(held()["block"].asString());
	bool fits = true;
	for (const v3s16 &p : record::blocks(box)) {
		if (!fits)
			break;
		bool valid;
		const MapNode n = map.getNode(p, &valid);
		if (!valid)
			continue;
		const shape::Shape *s = map.getShape(p);
		const blocks::Room room = blocks::room({ .features = ndef->get(n), .content = n.getContent(), .shape = s,
			.built = !map.getPlaced(p).empty() }, placing);
		if (room == blocks::Room::OPEN)
			continue;
		fits = room != blocks::Room::BLOCKED;
		const v3s32 base = record::world(p, v3s16(0, 0, 0));
		for (s32 y = std::max(box.min.Y, base.Y); fits && y <= std::min(box.max.Y, base.Y + 15); y++)
			for (s32 z = std::max(box.min.Z, base.Z); fits && z <= std::min(box.max.Z, base.Z + 15); z++)
				for (s32 x = std::max(box.min.X, base.X); fits && x <= std::min(box.max.X, base.X + 15); x++)
					fits = !s->has(v3s16(x - base.X, y - base.Y, z - base.Z));
	}
	// it must rest against something: the ground, a block, another placed
	const auto solid = [&](v3s32 c) {
		const v3s16 p(c.X >> 4, c.Y >> 4, c.Z >> 4); // sixteenths to their block (floor)
		bool valid;
		const MapNode n = map.getNode(p, &valid);
		if (!valid || ndef->get(n).buildable_to)
			return false;
		const shape::Shape *s = map.getShape(p);
		return !s || s->has(v3s16(c.X & 15, c.Y & 15, c.Z & 15));
	};
	return fits && record::touches(box, solid);
}

std::optional<Cutting::Aim> Cutting::placingAim(const PointedThing &pointed) const
{
	const v3f dir = m_ray.getVector().normalize();
	const f32 hit = pointed.type == POINTEDTHING_NODE ? pointed.intersection_point.getDistanceFrom(m_ray.start) : 1e9f;
	// between two things placed, nearer than what the line hits: there, in the air
	if (m_mode != Mode::Free)
		if (const std::optional<Between> b = between(std::min(hit, m_ray.getLength()))) {
			Aim air = airAt(m_ray.start + dir * b->t, dir);
			air.between = b->middle;
			return air;
		}
	if (hit <= RANGE)
		return aimed(pointed);
	// past reach: on the ground under where the line ends (as if on the top of the
	// sixteenth below it), or in the air there if there's none near under it
	const v3f end = m_ray.end / BS * shape::STEPS + v3f(shape::STEPS / 2.0f);
	v3s32 below(std::floor(end.X), std::floor(end.Y) - 1, std::floor(end.Z));
	Map &map = m_opts.client->getEnv().getMap();
	const NodeDefManager *ndef = m_opts.client->ndef();
	for (int down = 0; down <= DROP; down++) {
		const v3s16 p = blockAt(below) - v3s16(0, down, 0);
		bool valid;
		const MapNode n = map.getNode(p, &valid);
		if (!valid || ndef->get(n).buildable_to)
			continue;
		// its top: the highest sixteenth there in the column (a cut block's shape, else whole)
		const shape::Shape *s = map.getShape(p);
		const v3s32 base = record::world(p, v3s16(0, 0, 0));
		const v3s16 at(below.X - base.X, 0, below.Z - base.Z);
		s16 top = shape::STEPS - 1;
		while (s && top >= 0 && !s->has(v3s16(at.X, top, at.Z)))
			top--;
		if (top < 0)
			continue;
		below = base + v3s32(at.X, top, at.Z);
		break;
	}
	const v3s16 node = blockAt(below);
	const v3s32 in = below - record::world(node, v3s16(0, 0, 0));
	return Aim{ node, v3s16(0, 1, 0), v3s16(in.X, in.Y, in.Z) };
}

std::optional<Cutting::Between> Cutting::between(f32 before) const
{
	// what's placed round the line: every block it passes and those beside it
	const v3f dir = m_ray.getVector().normalize();
	std::vector<record::Member> members;
	for (f32 t = 0; t <= before; t += 0.5f * BS)
		for (const record::Member &m : near(peel::Box{ cellAt(m_ray.start + dir * t), cellAt(m_ray.start + dir * t) }))
			if (std::none_of(members.begin(), members.end(), [&](const record::Member &o) {
					return o.box.min == m.box.min && o.box.max == m.box.max; }))
				members.push_back(m);
	// the point along it with something placed to each side of it, each within GAP: the nearest such
	for (f32 t = 0; t <= before; t += BS / 8) {
		const v3s32 c = cellAt(m_ray.start + dir * t);
		int sides = 0;
		v3s32 first;
		const record::Member *one = nullptr;
		for (const record::Member &m : members) {
			const v3s32 nearest(std::clamp(c.X, m.box.min.X, m.box.max.X), std::clamp(c.Y, m.box.min.Y, m.box.max.Y),
					std::clamp(c.Z, m.box.min.Z, m.box.max.Z));
			const v3s32 off = nearest - c;
			if (off == v3s32(0, 0, 0) || std::abs(off.X) + std::abs(off.Y) + std::abs(off.Z) > GAP)
				continue;
			// one each side: the second's off the other way from the first
			if (sides == 0) {
				first = off;
				sides = 1;
				one = &m;
			} else if (off.X * first.X + off.Y * first.Y + off.Z * first.Z < 0) {
				return Between{ t, one->box.min + one->box.max + m.box.min + m.box.max };
			}
		}
	}
	return std::nullopt;
}

Cutting::Aim Cutting::airAt(v3f at, v3f dir)
{
	// laid against an imagined face turned to them, across the way they look
	const int axis = std::abs(dir.X) >= std::abs(dir.Y) && std::abs(dir.X) >= std::abs(dir.Z) ? 0 :
			std::abs(dir.Y) >= std::abs(dir.Z) ? 1 : 2;
	v3s16 face(0, 0, 0);
	const f32 d = axis == 0 ? dir.X : axis == 1 ? dir.Y : dir.Z;
	(axis == 0 ? face.X : axis == 1 ? face.Y : face.Z) = d > 0 ? -1 : 1;
	const v3s32 behind = cellAt(at) - v3s32(face.X, face.Y, face.Z);
	const v3s16 node = blockAt(behind);
	const v3s32 in = behind - record::world(node, v3s16(0, 0, 0));
	return Aim{ node, face, v3s16(in.X, in.Y, in.Z) };
}

std::vector<record::Member> Cutting::near(const peel::Box &box) const
{
	Map &map = m_opts.client->getEnv().getMap();
	std::vector<record::Member> out;
	const v3s32 grow(GAP, GAP, GAP);
	for (const v3s16 &p : record::blocks(peel::Box{ box.min - grow, box.max + grow }))
		for (const record::Member &m : map.getPlaced(p))
			if (std::none_of(out.begin(), out.end(), [&](const record::Member &o) {
					return o.box.min == m.box.min && o.box.max == m.box.max; }))
				out.push_back(m);
	return out;
}

} // namespace cut
