// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/error/error.h"
#include "src/engine/runtime/game/fell/felled.h"

#include "src/engine/runtime/game/fell/rods.h"
#include "src/engine/engine.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/sim/pile/piles.h"
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/runtime/sim/machines/piece/machine.h"
#include "src/engine/runtime/sim/machines/workshop/entities.h"
#include "src/engine/runtime/sim/machines/workshop/motion.h"
#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/platform/system/log.h"
#include <algorithm>
#include <cmath>

namespace fell {

namespace {
constexpr s32 S = shape::STEPS;
s32 down(s32 v, s32 by) { return v >= 0 ? v / by : -((-v + by - 1) / by); }
// A world sixteenth's middle (sixteenths, as doubles summed) in a machine's frame whose node (0, 0, 0) is `origin` (BS).
v3f framed(double x, double y, double z, v3s16 origin)
{
	return v3f((float)(x / S - 0.5 - origin.X), (float)(y / S - 0.5 - origin.Y), (float)(z / S - 0.5 - origin.Z)) * BS;
}
} // namespace

void Felled::fall(engine::World &world, const Snap &snap)
{
	ServerEnvironment &env = *world.env;
	Map &map = env.getMap();
	const Trees::Tree &tree = snap.tree;
	// what of it is over the break: each node's part of it, and the stump's part of those it breaks through
	struct Lifted
	{
		v3s16 at;
		MapNode node;
		shape::Shape over;
		std::optional<shape::Shape> under; // the stump's part of a node it breaks through
	};
	std::vector<Lifted> lifted;
	double butt_x = 0, butt_z = 0, butt_cells = 0;
	s32 top = snap.layer;
	for (const auto &[rel, grew] : *tree.wood) {
		const v3s16 at = tree.foot + rel;
		if (at.Y * S + S - 1 <= snap.layer)
			continue;
		bool valid;
		const MapNode n = map.getNode(at, &valid);
		if (!valid || n.getContent() != snap.wood)
			continue;
		const shape::Shape *cut = map.getShape(at);
		const shape::Shape now = cut ? *cut : shape::Shape::whole();
		shape::Shape over, under;
		for (s32 y = 0; y < S; y++)
			for (s32 z = 0; z < S; z++) {
				const u16 row = now.row(y, z);
				const s32 wy = at.Y * S + y;
				(wy > snap.layer ? over : under).setRow(y, z, row);
				if (wy <= snap.layer || !row)
					continue;
				top = std::max(top, wy);
				if (wy == snap.layer + 1)
					for (u16 r = row; r; r &= r - 1) {
						butt_x += at.X * S + __builtin_ctz(r) + 0.5;
						butt_z += at.Z * S + z + 0.5;
						butt_cells++;
					}
			}
		if (!over.empty())
			lifted.push_back({ at, n, over, under.empty() ? std::nullopt : std::optional<shape::Shape>(under) });
	}
	if (lifted.empty() || butt_cells == 0) {
		warningstream << "fell: the tree at " << tree.foot << " snapped with nothing over its break" << std::endl;
		return;
	}
	// its machine: a part for each 16 blocks of it, on one grid from its least node
	v3s16 origin = lifted.front().at;
	for (const Lifted &l : lifted)
		origin = v3s16(std::min(origin.X, l.at.X), std::min(origin.Y, l.at.Y), std::min(origin.Z, l.at.Z));
	std::map<v3s16, piece::Object> parts;
	for (const Lifted &l : lifted) {
		const v3s16 rel = l.at - origin, part(rel.X / piece::SIDE, rel.Y / piece::SIDE, rel.Z / piece::SIDE);
		auto it = parts.try_emplace(part, env.getGameDef()).first;
		const v3s16 local = rel - part * piece::SIDE;
		it->second.design().map().setNode(local, l.node);
		if (!l.over.isWhole())
			it->second.design().map().setShape(local, l.over);
	}
	piece::Machine machine(env.getGameDef());
	for (auto &[part, object] : parts) {
		object.build();
		machine.add({ std::move(object), piece::Pose{ v3s32(part.X, part.Y, part.Z) * (piece::SIDE * S), 0 } });
	}
	machine.carry({ tree.sprig, tree.foot - origin });
	// (what's solid where it's made: the map, but of what it lifts only what's left, the stump's part)
	std::map<v3s16, const Lifted *> lifting;
	for (const Lifted &l : lifted)
		lifting[l.at] = &l;
	const NodeDefManager *ndef = world.nodes.get();
	const auto solid = [&](v3f p) {
		const v3f world = p + v3f::from(origin);
		const v3s16 at = floatToInt(world * BS, BS);
		const auto own = lifting.find(at);
		bool valid;
		const MapNode n = map.getNode(at, &valid);
		if (!valid || !ndef->get(n).walkable)
			return false;
		const shape::Shape *shape = own != lifting.end() ? (own->second->under ? &*own->second->under : nullptr) : map.getShape(at);
		if (own != lifting.end() && !shape)
			return false;
		if (!shape)
			return true;
		const v3f in = (world - v3f::from(at) + v3f(0.5f)) * (float)S;
		const v3s16 cell(std::clamp((s16)in.X, (s16)0, (s16)(S - 1)), std::clamp((s16)in.Y, (s16)0, (s16)(S - 1)),
				std::clamp((s16)in.Z, (s16)0, (s16)(S - 1)));
		return shape->has(cell);
	};
	const std::vector<piece::Machine::Rod> all = rods::of(tree, snap.layer + 1, std::sqrt(butt_cells / M_PI), origin), clear = rods::clear(all, solid);
	if (clear.empty()) {
		warningstream << "fell: the tree at " << tree.foot << " snapped, but none of it is clear to fall" << std::endl;
		return;
	}
	machine.collideAs(clear);
	// its hinge: the uncut wood by its notch, a line across its butt near its edge the way it falls (its butt as round
	// as it has sixteenths), on the break: all of the butt's behind it, so it turns over the stump, not into it
	const double reach = std::sqrt(butt_cells / M_PI) * 0.9;
	const double hinge_x = butt_x / butt_cells + snap.way_x * reach, hinge_z = butt_z / butt_cells + snap.way_z * reach;
	const v3f hinge = framed(hinge_x, snap.layer + 1, hinge_z, origin);
	Falling falling{ 0, snap.way_x, snap.way_z, hinge, framed(butt_x / butt_cells, top, butt_z / butt_cells, origin) };
	// made first: if it can't be, the tree stands as it is
	try {
		falling.object = workshop::Entities(env, env.getGameDef()).spawn(intToFloat(origin, BS), v3f(0), machine).getId();
	} catch (const err::Error &e) {
		warningstream << "fell: the tree at " << tree.foot << " snapped, but couldn't be made to fall: " << e.render() << std::endl;
		return;
	}
	// then taken out of the map: what's over the break, and the crown at its foot
	std::map<v3s16, MapBlock *> modified;
	for (const Lifted &l : lifted) {
		if (l.under)
			map.setShape(l.at, *l.under);
		else
			map.removeNodeAndUpdate(l.at, modified);
	}
	const v3s16 foot_block = getNodeBlockPos(tree.foot);
	if (MapBlock *block = map.getBlockNoCreateNoEx(foot_block)) {
		block->m_sprigs.erase(tree.foot - foot_block * MAP_BLOCKSIZE);
		block->raiseModified(MOD_STATE_WRITE_NEEDED, MOD_REASON_SET_NODE);
		modified[foot_block] = block;
	}
	MapEditEvent event;
	event.type = MEET_OTHER;
	event.setModifiedBlocks(modified);
	map.dispatchEvent(event);
	actionstream << "fell: the tree at " << tree.foot << " fell, " << lifted.size() << " blocks of it in " << parts.size()
			<< " pieces, colliding as " << clear.size() << " rods (" << all.size() - clear.size() << " started in something), object "
			<< falling.object << std::endl;
	m_falling.push_back(std::move(falling));
}

void Felled::step(engine::World &world, float dtime)
{
	workshop::Workshop *workshop = world.machines.get();
	if (!workshop || m_falling.empty())
		return;
	workshop::Motion &motion = workshop->motion();
	ServerEnvironment &env = *world.env;
	for (auto it = m_falling.begin(); it != m_falling.end();) {
		Falling &f = *it;
		auto *obj = dynamic_cast<EntitySAO *>(env.getActiveObject(f.object));
		if (!obj || obj->isGone()) {
			warningstream << "fell: a felled tree (object " << f.object << ") went before it lay still" << std::endl;
			it = m_falling.erase(it);
			continue;
		}
		f.age += dtime;
		const std::optional<float> mass = motion.mass(f.object);
		const v3f up = workshop::turned(workshop::quatOf(obj->getRotation()), v3f(0, 1, 0));
		const float lean = std::acos(std::clamp(up.Y, -1.f, 1.f));
		if (f.pushed && !f.torn && lean < TIPPED) {
			// its top pushed the way it goes, as a feller's wedges do, till its weight's past its hinge (standing
			// straight, its weight's behind it: it would sit back on its stump)
			const v3f top = obj->getBasePosition() + workshop::turned(workshop::quatOf(obj->getRotation()), f.top);
			motion.impulse(f.object, v3f((float)f.way_x, 0, (float)f.way_z) * (*mass * WEDGE * dtime * BS), top);
		}
		if (!f.pushed && mass) {
			// held by its own wood at its hinge, where that is now (physics has had it a step), and pushed from the next
			const v3f at = obj->getBasePosition() + workshop::turned(workshop::quatOf(obj->getRotation()), f.hinge);
			motion.pin(*obj, std::pair{ at, v3f(-(float)f.way_z, 0, (float)f.way_x) });
			f.pushed = true;
		}
		if (f.pushed && !f.torn) {
			// stalled: it's leant no further for a while (caught on something), and its hinge takes its weight
			f.stalled = lean > f.most_lean + STALLS ? 0 : f.stalled + dtime;
			f.most_lean = std::max(f.most_lean, lean);
			if (lean > TEARS)
				tear(motion, *obj, f, "it leant over");
			else if (f.stalled > STALLED)
				tear(motion, *obj, f, "it stalled, caught");
			else if (f.age > LONGEST_HELD)
				tear(motion, *obj, f, "it was held too long");
		}
		const std::optional<v3f> velocity = motion.velocity(f.object);
		f.still = f.torn && velocity && velocity->getLength() / BS < RESTING ? f.still + dtime : 0;
		if (f.still < SETTLED && f.age < LONGEST) {
			++it;
			continue;
		}
		actionstream << "fell: a felled tree (object " << f.object << ") lies " << (f.still >= SETTLED ? "still" : "moving still")
				<< " after " << f.age << " s, at (" << obj->getBasePosition().X / BS << ", " << obj->getBasePosition().Y / BS
				<< ", " << obj->getBasePosition().Z / BS << "), leaning " << lean * 180 / M_PI
				<< "°" << std::endl;
		it = m_falling.erase(it);
	}
}

void Felled::tear(workshop::Motion &motion, EntitySAO &obj, Falling &f, const char *why)
{
	motion.pin(obj, std::nullopt);
	f.torn = true;
	actionstream << "fell: a felled tree's hinge (object " << f.object << ") tore: " << why << ", after " << f.age << " s" << std::endl;
}

} // namespace fell
