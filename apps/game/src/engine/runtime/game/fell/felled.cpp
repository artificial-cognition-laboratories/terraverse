// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/fell/felled.h"
#include "src/engine/build/make/place/terra_leaves.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/game/kinds/kinds.h"
#include "src/engine/platform/util/math/numeric.h"
#include <algorithm>
#include <cmath>

namespace fell {

namespace {
constexpr s32 S = shape::STEPS;
// what's given, popped from its stump a little up and out
void give(ServerEnvironment &env, v3f at, const ItemStack &stack);
}

void Felled::fall(engine::World &world, const Snap &snap)
{
	ServerEnvironment &env = *world.env;
	Map &map = env.getMap();
	const Trees::Tree &tree = snap.tree;
	// what of it is over the break: each node's part of it, and the stump's part of those it breaks through
	s32 thick = 0, thin = 0, nodes = 0;
	MapNode wood;
	std::map<v3s16, MapBlock *> modified;
	std::vector<std::pair<v3s16, std::optional<shape::Shape>>> taking;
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
		shape::Shape under;
		s32 over = 0;
		for (s32 y = 0; y < S; y++)
			for (s32 z = 0; z < S; z++) {
				const u16 row = now.row(y, z);
				if (at.Y * S + y > snap.layer)
					over += __builtin_popcount(row);
				else
					under.setRow(y, z, row);
			}
		if (over == 0)
			continue;
		(over >= THICK ? thick : thin) += over;
		wood = n;
		nodes++;
		taking.emplace_back(at, under.empty() ? std::nullopt : std::optional<shape::Shape>(under));
	}
	if (taking.empty()) {
		warningstream << "fell: the tree at " << tree.foot << " snapped with nothing over its break" << std::endl;
		return;
	}
	// taken out of the map: what's over the break, and the crown at its foot
	for (const auto &[at, under] : taking) {
		if (under)
			map.setShape(at, *under);
		else
			map.removeNodeAndUpdate(at, modified);
	}
	// its leaves with it (2026-12-24: the map's, terra_leaves.h), each of its cells still there; a neighbour's in the
	// same node stay
	const content_t leaf = terra::plantBlocks(world.nodes.get()).leaf;
	for (const auto &[at, cells] : terra::leafShapes(*tree.grown, tree.foot, tree.sprig)) {
		bool valid;
		if (map.getNode(at, &valid).getContent() != leaf || !valid)
			continue;
		const shape::Shape *cut = map.getShape(at);
		shape::Shape left = cut ? *cut : shape::Shape::whole();
		for (s32 y = 0; y < S; y++)
			for (s32 z = 0; z < S; z++)
				left.setRow(y, z, left.row(y, z) & (u16)~cells.row(y, z));
		if (left.empty())
			map.removeNodeAndUpdate(at, modified);
		else
			map.setShape(at, left);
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
	// given at its stump, just over the break
	IItemDefManager *idef = env.getGameDef()->idef();
	const v3f stump = v3f(tree.foot.X, (float)(snap.layer + 1) / S + 0.3f, tree.foot.Z);
	const u16 logs = (u16)std::max<s32>(thick > 0 ? 1 : 0, (thick + shape::CELLS / 2) / shape::CELLS);
	const u16 sticks = (u16)std::clamp<s32>((thin + PER_STICK / 2) / PER_STICK, logs == 0 ? 1 : 0, MOST_STICKS);
	for (const ItemStack &log : interact::drops(world.nodes.get(), idef, wood))
		for (u16 k = 0; k < logs; k++)
			give(env, stump, ItemStack(log.name, log.count, 0, idef));
	if (sticks > 0 && idef->isKnown(STICK))
		give(env, stump, ItemStack(STICK, sticks, 0, idef));
	actionstream << "fell: the tree at " << tree.foot << " popped: " << nodes << " blocks of wood over its break, given as "
			<< logs << " logs and " << sticks << " sticks" << std::endl;
}

namespace {
void give(ServerEnvironment &env, v3f at, const ItemStack &stack)
{
	if (EntitySAO *obj = spawnItem(env, at + v3f(myrand_range(-0.3f, 0.3f), 0, myrand_range(-0.3f, 0.3f)), stack))
		obj->setVelocity(v3f(myrand_range(-1.5f, 1.5f), myrand_range(2.f, 3.5f), myrand_range(-1.5f, 1.5f)) * BS);
}
} // namespace

} // namespace fell
