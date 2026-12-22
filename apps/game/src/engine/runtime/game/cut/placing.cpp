// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Cuts' placing (cuts.h): members put into the world as timber, remembered
// there (record.h), and given back whole when broken. Cutting itself is cuts.cpp.

#include "src/engine/runtime/game/cut/cuts.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/sim/pile/piles.h"
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/build/define/content/nodedef.h"
#include "library/universe/form/cut/cut.h"
#include "src/engine/build/define/content/nodemetadata.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/game/cut/blocks.h"
#include "src/engine/runtime/game/interact/interact.h"
#include <algorithm>
#include <cmath>

namespace cut {

namespace {
// How far along the line from `from` along `dir` it enters `box`: a slab test; past every box it misses (1e9).
f32 entered(const aabb3f &box, v3f from, v3f dir);
} // namespace

void Cuts::place(engine::World &world, PlayerSAO *who, const Json::Value &payload)
{
	const std::string name = who->getPlayer()->getName();
	// where its lowest corner goes (world sixteenths), as the client laid and lined it up;
	// and its along, across and in: which world axis each lies on, each once
	const Json::Value &at = payload["at"], &a = payload["axes"];
	const auto ints = [](const Json::Value &v) {
		return v.isArray() && v.size() == 3 && v[0].isInt() && v[1].isInt() && v[2].isInt();
	};
	if (!ints(at) || !ints(a) || a[0].asInt() + a[1].asInt() + a[2].asInt() != 3 || a[0].asInt() * a[1].asInt() * a[2].asInt() != 0 ||
			std::max({ a[0].asInt(), a[1].asInt(), a[2].asInt() }) != 2 || std::min({ a[0].asInt(), a[1].asInt(), a[2].asInt() }) != 0) {
		warningstream << "cut: " << name << " placed a member that isn't { at, axes }" << std::endl;
		return;
	}
	const v3s32 corner(at[0].asInt(), at[1].asInt(), at[2].asInt());
	const v3f where = v3f(corner.X, corner.Y, corner.Z) / shape::STEPS * BS;
	if (who->getEyePosition().getDistanceFrom(where) > REACH * BS) {
		warningstream << "cut: " << name << " placed a member out of reach, at " << corner << std::endl;
		return;
	}
	ItemStack selected, hand;
	ItemStack held = who->getWieldedItem(&selected, &hand);
	std::optional<Member> member = placesAs(world, held.name);
	if (!member)
		return refuse(world, who, "Hold a member to place it.");
	// a block placed by parts: a half- or quarter-metre cube of itself. TEMP(2026-12-22): it costs a whole block,
	// and digging it gives one back, until an amount can be less than a block
	if (payload.isMember("part") && !m_members.count(held.name)) {
		const int part = payload["part"].asInt();
		if (part != blocks::HALF && part != blocks::QUARTER) {
			warningstream << "cut: " << name << " placed a block by a part it isn't placed by: " << part << std::endl;
			return;
		}
		member->box = { (s16)part, (s16)part, (s16)part };
	}

	const int axis = a[0].asInt(); // its grain
	const v3s32 dims = peel::dims(member->box, { a[0].asInt(), a[1].asInt(), a[2].asInt() });
	const peel::Box box{ corner, corner + dims - v3s32(1, 1, 1) };
	Map &map = world.env->getMap();
	const NodeDefManager *ndef = world.nodes.get();
	const content_t timber = ndef->getId(member->timber);
	const bool is_timber = ndef->get(timber).groups.count("timber");
	// its grain, if it has one (a log, timber); else as it comes
	const u8 param2 = ndef->get(timber).rotates ? peel::facedir(axis) : 0;
	// each block it goes into: what's there now and what it'll be, all checked before any is written
	std::vector<std::pair<v3s16, shape::Shape>> writes;
	std::vector<v3s16> taken; // cut ground it goes into
	for (const v3s16 &p : record::blocks(box)) {
		bool valid;
		const MapNode n = map.getNode(p, &valid);
		if (!valid)
			return refuse(world, who, "That's not loaded yet.");
		// its own kind already there (a post the beam meets) is shared: it keeps its own way; cut ground is taken
		const shape::Shape *was = map.getShape(p);
		const blocks::Room room = blocks::room({ .features = ndef->get(n), .content = n.getContent(), .shape = was,
			.built = !members(world, p).empty() }, timber, is_timber);
		if (room == blocks::Room::BLOCKED)
			return refuse(world, who, "Something's in the way there.");
		if (room == blocks::Room::TAKEN)
			taken.push_back(p);
		shape::Shape s = room == blocks::Room::OPEN ? shape::Shape() : *was;
		const v3s32 base = record::world(p, v3s16(0, 0, 0));
		for (s32 cy = std::max(box.min.Y, base.Y); cy <= std::min(box.max.Y, base.Y + shape::STEPS - 1); cy++)
			for (s32 cz = std::max(box.min.Z, base.Z); cz <= std::min(box.max.Z, base.Z + shape::STEPS - 1); cz++)
				for (s32 cx = std::max(box.min.X, base.X); cx <= std::min(box.max.X, base.X + shape::STEPS - 1); cx++) {
					const v3s16 cell(cx - base.X, cy - base.Y, cz - base.Z);
					if (s.has(cell))
						return refuse(world, who, "Something's in the way there.");
					s.set(cell, true);
				}
		writes.push_back({ p, s });
	}
	// it must rest against something: the ground, a block, another member
	const auto solid = [&](v3s32 c) {
		const v3s16 p(c.X >> 4, c.Y >> 4, c.Z >> 4); // sixteenths to their block (floor)
		bool valid;
		const MapNode n = map.getNode(p, &valid);
		if (!valid || ndef->get(n).buildable_to)
			return false;
		const shape::Shape *s = map.getShape(p);
		return !s || s->has(v3s16(c.X & 15, c.Y & 15, c.Z & 15));
	};
	if (!record::touches(box, solid))
		return refuse(world, who, "It needs something to rest against.");
	// the cut ground it goes into becomes what's placed, its shape kept, so it stands flush on it: the ground given
	// back (a block of it for half a block or more). TEMP(2026-12-22): a block holds one material, so what's placed
	// takes the ground it shares a block with; until a block can hold two, its footing is of it.
	for (const v3s16 &p : taken)
		if (map.getShape(p)->count() * 2 >= shape::CELLS)
			for (const ItemStack &dug : interact::drops(ndef, world.items.get(), map.getNode(p)))
				give(world, who, p, dug);
	for (const auto &[p, s] : writes) {
		if (map.getNode(p).getContent() != timber)
			map.addNodeWithEvent(p, MapNode(timber, 0, param2));
		map.setShape(p, s);
	}
	remember(world, { held.name, box });
	held.remove(1);
	if (who->setWieldedItem(held))
		world.people.inventory(who->getPlayer(), true);
	actionstream << "cut: " << name << " placed " << held.name << " at " << corner << std::endl;
}

void Cuts::lift(engine::World &world, PlayerSAO *who, const Json::Value &payload)
{
	const std::string name = who->getPlayer()->getName();
	const std::optional<v3s16> node = vec(payload["node"]), aimed = vec(payload["aim"]);
	if (!node || !aimed || !shape::Shape::inside(*aimed)) {
		warningstream << "cut: " << name << " broke a member that isn't { node, aim }" << std::endl;
		return;
	}
	if (who->getEyePosition().getDistanceFrom(intToFloat(*node, BS)) > REACH * BS) {
		warningstream << "cut: " << name << " broke a member out of reach, at " << *node << std::endl;
		return;
	}
	Map &map = world.env->getMap();
	const ContentFeatures &f = world.nodes.get()->get(map.getNode(*node));
	auto wood = m_woods.find(f.name);
	if (wood == m_woods.end() || f.name != wood->second.timber)
		return;
	std::optional<record::Member> m = record::at(members(world, *node), record::world(*node, *aimed));
	// lying flat, it comes off the top of what of its kind is stacked on it
	const auto member = m ? m_members.find(m->item) : m_members.end();
	if (member != m_members.end() && m->box.max.Y - m->box.min.Y + 1 == member->second.box.in)
		for (bool up = true; up;) {
			std::vector<peel::Box> same;
			for (const v3s16 &p : record::blocks(peel::Box{ m->box.min, m->box.max + v3s32(0, 1, 0) }))
				for (const record::Member &n : members(world, p))
					if (n.item == m->item)
						same.push_back(n.box);
			const std::optional<peel::Box> above = stack::above(m->box, same);
			if ((up = above.has_value()))
				m->box = *above;
		}
	// whole, every sixteenth of it still there; else it's been cut, and what's here is timber
	bool whole = m.has_value();
	for (const v3s16 &p : m ? record::blocks(m->box) : std::vector<v3s16>()) {
		const shape::Shape *s = map.getShape(p);
		const v3s32 base = record::world(p, v3s16(0, 0, 0));
		for (s32 y = std::max(m->box.min.Y, base.Y); whole && y <= std::min(m->box.max.Y, base.Y + 15); y++)
			for (s32 z = std::max(m->box.min.Z, base.Z); whole && z <= std::min(m->box.max.Z, base.Z + 15); z++)
				for (s32 x = std::max(m->box.min.X, base.X); whole && x <= std::min(m->box.max.X, base.X + 15); x++)
					whole = world.nodes.get()->get(map.getNode(p)).groups.count("timber") &&
							(!s || s->has(v3s16(x - base.X, y - base.Y, z - base.Z)));
	}
	if (!whole) {
		if (m)
			forget(world, m->box);
		return offcuts(world, who, *node, wood->second.id);
	}
	back(world, who, *node, *m);
}


void Cuts::back(engine::World &world, PlayerSAO *who, v3s16 node, const record::Member &member)
{
	Map &map = world.env->getMap();
	const record::Member *m = &member;
	forget(world, m->box);
	for (const v3s16 &p : record::blocks(m->box)) {
		const shape::Shape *s = map.getShape(p);
		const v3s32 base = record::world(p, v3s16(0, 0, 0));
		const v3s32 lo(std::max(m->box.min.X, base.X), std::max(m->box.min.Y, base.Y), std::max(m->box.min.Z, base.Z));
		const v3s32 hi(std::min(m->box.max.X, base.X + 15), std::min(m->box.max.Y, base.Y + 15), std::min(m->box.max.Z, base.Z + 15));
		const shape::Shape left = peel::without(s ? *s : shape::Shape::whole(),
				v3s16(lo.X - base.X, lo.Y - base.Y, lo.Z - base.Z), v3s16(hi.X - base.X, hi.Y - base.Y, hi.Z - base.Z));
		if (left.empty())
			map.removeNodeWithEvent(p);
		else
			map.setShape(p, left);
	}
	ItemStack got;
	got.name = m->item;
	got.count = 1;
	give(world, who, node, got);
	actionstream << "cut: " << who->getPlayer()->getName() << " took back " << m->item << " at " << node << std::endl;
}

bool Cuts::dig(engine::World &world, PlayerSAO *who, v3s16 p)
{
	Map &map = world.env->getMap();
	const ContentFeatures &f = world.nodes.get()->get(map.getNode(p));
	// a block placed at sixteenths (blocks.h) comes back whole, from whichever of its blocks it's dug at
	// (of several in it, halves, the one they look at: the first along their eye's line)
	if (!f.groups.count("timber")) {
		v3f dir(0, 0, 1);
		dir.rotateYZBy(who->getLookPitch());
		dir.rotateXZBy(who->getRotation().Y);
		const v3f eye = who->getEyePosition();
		const record::Member *seen = nullptr;
		f32 nearest = 1e9f;
		const std::vector<record::Member> here = members(world, p);
		for (const record::Member &m : here) {
			if (m.item != f.name)
				continue;
			const auto edge = [](s32 c) { return (c / (f32)shape::STEPS - 0.5f) * BS; };
			const aabb3f box(edge(m.box.min.X), edge(m.box.min.Y), edge(m.box.min.Z),
					edge(m.box.max.X + 1), edge(m.box.max.Y + 1), edge(m.box.max.Z + 1));
			const f32 at = entered(box, eye, dir);
			if (!seen || at < nearest) {
				seen = &m;
				nearest = at;
			}
		}
		if (seen) {
			const record::Member m = *seen;
			back(world, who, p, m);
			return true;
		}
	}
	auto wood = m_woods.find(f.name);
	if (wood == m_woods.end() || f.name != wood->second.timber)
		return false;
	offcuts(world, who, p, wood->second.id);
	return true;
}

void Cuts::offcuts(engine::World &world, PlayerSAO *who, v3s16 p, const std::string &wood)
{
	Map &map = world.env->getMap();
	const shape::Shape *was = map.getShape(p);
	const size_t cells = was ? was->count() : shape::CELLS;
	// what was placed partly in it isn't whole any more
	forget(world, peel::Box{ record::world(p, v3s16(0, 0, 0)), record::world(p, v3s16(15, 15, 15)) });
	map.removeNodeWithEvent(p);
	ItemStack got;
	got.name = "core:offcut_" + wood;
	got.count = std::max<u16>(1, (u16)std::lround(double(cells) / m_offcut_cells));
	give(world, who, p, got);
}

void Cuts::remember(engine::World &world, const record::Member &member)
{
	for (const v3s16 &p : record::blocks(member.box)) {
		std::vector<record::Member> here = members(world, p);
		here.push_back(member);
		keep(world, p, here);
	}
}

void Cuts::forget(engine::World &world, const peel::Box &box)
{
	// every member meeting it, found in the blocks it's in, forgotten in every block they're in
	std::vector<record::Member> gone;
	for (const v3s16 &p : record::blocks(box))
		for (const record::Member &m : members(world, p))
			if (record::meets(m.box, box))
				gone.push_back(m);
	for (const record::Member &g : gone)
		for (const v3s16 &p : record::blocks(g.box)) {
			std::vector<record::Member> here = members(world, p);
			here.erase(std::remove_if(here.begin(), here.end(), [&](const record::Member &m) {
				return m.item == g.item && m.box.min == g.box.min && m.box.max == g.box.max;
			}), here.end());
			keep(world, p, here);
		}
}

std::vector<record::Member> Cuts::members(engine::World &world, v3s16 p)
{
	const NodeMetadata *meta = world.env->getMap().getNodeMetadata(p);
	return meta ? record::read(meta->getString(record::KEY)) : std::vector<record::Member>();
}

void Cuts::keep(engine::World &world, v3s16 p, const std::vector<record::Member> &members)
{
	Map &map = world.env->getMap();
	NodeMetadata *meta = map.getNodeMetadata(p);
	if (!meta) {
		if (members.empty())
			return;
		meta = new NodeMetadata(world.items.get());
		map.setNodeMetadata(p, meta);
	}
	meta->setString(record::KEY, record::write(members));
	// so it's saved, and sent
	MapEditEvent event;
	event.type = MEET_BLOCK_NODE_METADATA_CHANGED;
	event.setPositionModified(p);
	map.dispatchEvent(event);
}

} // namespace cut

namespace cut {
namespace {
f32 entered(const aabb3f &box, v3f from, v3f dir)
{
	f32 in = 0, out = 1e9f;
	const f32 o[3] = { from.X, from.Y, from.Z }, d[3] = { dir.X, dir.Y, dir.Z };
	const f32 lo[3] = { box.MinEdge.X, box.MinEdge.Y, box.MinEdge.Z }, hi[3] = { box.MaxEdge.X, box.MaxEdge.Y, box.MaxEdge.Z };
	for (int a = 0; a < 3; a++) {
		if (std::abs(d[a]) < 1e-6f) {
			if (o[a] < lo[a] || o[a] > hi[a])
				return 1e9f;
			continue;
		}
		f32 t0 = (lo[a] - o[a]) / d[a], t1 = (hi[a] - o[a]) / d[a];
		if (t0 > t1)
			std::swap(t0, t1);
		in = std::max(in, t0);
		out = std::min(out, t1);
	}
	return in <= out ? in : 1e9f;
}
} // namespace
} // namespace cut
