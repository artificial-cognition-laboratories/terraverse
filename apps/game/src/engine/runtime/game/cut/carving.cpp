// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Cuts' carving (cuts.h): a cube dug out of what's there, by parts (Tab) or at smoothed ground, 2026-12-22; its rows
// from where they stand, so a metre off the grid is carved out of the two blocks it's in (sprint 202).

#include "src/engine/runtime/game/cut/cuts.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/game/wear/wear.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/platform/system/log.h"
#include "library/universe/form/cut/cut.h"
#include "src/engine/runtime/game/cut/blocks.h"

namespace cut {

namespace {
constexpr int WHOLE = shape::STEPS * shape::STEPS * shape::STEPS; // sixteenth cubes in a block
} // namespace

void Cuts::carve(engine::World &world, PlayerSAO *who, const Json::Value &payload)
{
	const std::string name = who->getPlayer()->getName();
	const Json::Value &at = payload["at"];
	const int size = payload["size"].isInt() ? payload["size"].asInt() : 0;
	const bool ints = at.isArray() && at.size() == 3 && at[0].isInt() && at[1].isInt() && at[2].isInt();
	const v3s32 min = ints ? v3s32(at[0].asInt(), at[1].asInt(), at[2].asInt()) : v3s32(1, 1, 1);
	// across on its size's grid; up, on a quarter's: its rows start where they stand
	if (!ints || (size != 4 && size != 8 && size != 16) || min.X % size || min.Z % size || min.Y % blocks::QUARTER) {
		warningstream << "cut: " << name << " carved what isn't { at, size } on its grid" << std::endl;
		return;
	}
	const peel::Box box{ min, min + v3s32(size - 1, size - 1, size - 1) };
	const v3s16 at_node(min.X >> 4, min.Y >> 4, min.Z >> 4);
	if (who->getEyePosition().getDistanceFrom(intToFloat(at_node, BS)) > REACH * BS) {
		warningstream << "cut: " << name << " carved out of reach, at " << at_node << std::endl;
		return resend(world, box); // (their client showed it carved)
	}
	Map &map = world.env->getMap();
	const NodeDefManager *ndef = world.nodes.get();
	const v3s16 up(0, 1, 0);
	forget(world, box); // (what was placed there isn't whole)
	for (const v3s16 &p : record::blocks(box)) {
		// smoothed ground there, and what rises into it from below, cut as it lies (its top and what rose)
		map.settleGround(p - up);
		map.settleGround(p);
		const MapNode n = map.getNode(p);
		const ContentFeatures &f = ndef->get(n);
		if (n.getContent() == CONTENT_IGNORE || f.buildable_to || !f.diggable || f.liquid_type != LIQUID_NONE)
			continue;
		if (!map.getShape(p) && !blocks::carvable(f))
			continue; // (what's drawn as itself, furniture, is dug whole, never carved)
		const shape::Shape *was = map.getShape(p);
		const shape::Shape left = blocks::carved(was, p, box);
		// by the tool in hand, worn by as much of the block as comes away (sprint 204)
		const int cells = (was ? (int)was->count() : WHOLE) - (int)left.count();
		if (!wear::dig(world, *who, f.groups, (double)cells / WHOLE)) {
			resend(world, box); // (their client showed it carved)
			continue;
		}
		if (!left.empty()) {
			map.setShape(p, left);
			continue;
		}
		// all of it gone: its drops, once
		for (const ItemStack &dug : interact::drops(ndef, world.items.get(), n))
			give(world, who, p, dug);
		map.removeNodeWithEvent(p);
		actionstream << "cut: " << name << " carved out " << f.name << " at " << p << std::endl;
	}
	crumble(world, box); // what it left hanging, or held by nothing
}

} // namespace cut
