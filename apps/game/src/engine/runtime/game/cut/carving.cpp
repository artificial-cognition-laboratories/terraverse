// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Cuts' carving (cuts.h): a cube dug out of what's there, by parts (Tab) or at smoothed ground, 2026-12-22.

#include "src/engine/runtime/game/cut/cuts.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/platform/system/log.h"
#include "library/universe/form/cut/cut.h"
#include "src/engine/runtime/game/cut/blocks.h"

namespace cut {

void Cuts::carve(engine::World &world, PlayerSAO *who, const Json::Value &payload)
{
	const std::string name = who->getPlayer()->getName();
	const Json::Value &at = payload["at"];
	const int size = payload["size"].isInt() ? payload["size"].asInt() : 0;
	const bool ints = at.isArray() && at.size() == 3 && at[0].isInt() && at[1].isInt() && at[2].isInt();
	const v3s32 min = ints ? v3s32(at[0].asInt(), at[1].asInt(), at[2].asInt()) : v3s32(1, 1, 1);
	if (!ints || (size != 4 && size != 8 && size != 16) || min.X % size || min.Y % size || min.Z % size) {
		warningstream << "cut: " << name << " carved what isn't { at, size } on its grid" << std::endl;
		return;
	}
	const peel::Box box{ min, min + v3s32(size - 1, size - 1, size - 1) };
	const v3s16 p(min.X >> 4, min.Y >> 4, min.Z >> 4); // (on its grid, it's within one block)
	if (who->getEyePosition().getDistanceFrom(intToFloat(p, BS)) > REACH * BS) {
		warningstream << "cut: " << name << " carved out of reach, at " << p << std::endl;
		return;
	}
	Map &map = world.env->getMap();
	const NodeDefManager *ndef = world.nodes.get();
	// smoothed ground there, and what rises into it from below, cut as it lies (its top and what rose)
	const v3s16 up(0, 1, 0);
	map.settleGround(p - up);
	map.settleGround(p);
	const MapNode n = map.getNode(p);
	const ContentFeatures &f = ndef->get(n);
	if (n.getContent() == CONTENT_IGNORE || f.buildable_to || !f.diggable || f.liquid_type != LIQUID_NONE)
		return;
	forget(world, box); // (what was placed there isn't whole)
	const shape::Shape left = blocks::carved(map.getShape(p), p, box);
	if (!left.empty()) {
		map.setShape(p, left);
		return;
	}
	// all of it gone: its drops, once
	for (const ItemStack &dug : interact::drops(ndef, world.items.get(), n))
		give(world, who, p, dug);
	map.removeNodeWithEvent(p);
	actionstream << "cut: " << name << " carved out " << f.name << " at " << p << std::endl;
}

} // namespace cut
