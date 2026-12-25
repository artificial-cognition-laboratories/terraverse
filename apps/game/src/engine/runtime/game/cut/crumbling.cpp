// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Cuts' crumbling (cuts.h): what a carve leaves without support taken out after it (crumble.h, 2026-12-24).

#include "src/engine/runtime/game/cut/cuts.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/game/cut/blocks.h"
#include <unordered_map>

namespace cut {

namespace {

// A node as the rules read it, read once: its kind, and its shape if it's cut ground.
struct Read
{
	crumble::Kind kind = crumble::Kind::EMPTY;
	shape::Shape shape;
};
Read read(Map &map, const NodeDefManager &ndef, v3s16 p);

} // namespace

void Cuts::crumble(engine::World &world, const peel::Box &box)
{
	Map &map = world.env->getMap();
	const NodeDefManager *ndef = world.nodes.get();
	std::unordered_map<v3s16, Read> nodes;
	const auto at = [&](v3s16 p) -> const Read & {
		const auto [it, fresh] = nodes.try_emplace(p);
		if (fresh)
			it->second = read(map, *ndef, p);
		return it->second;
	};
	const std::vector<v3s32> fallen = crumble::falls({
		.node = [&](v3s16 p) { return at(p).kind; },
		.filled = [&](v3s16 p, v3s16 c) { return at(p).shape.has(c); },
	}, box);
	if (fallen.empty())
		return;
	// out of each node they're in, at once
	std::unordered_map<v3s16, shape::Shape> left;
	for (const v3s32 &c : fallen) {
		const v3s16 p(c.X >> 4, c.Y >> 4, c.Z >> 4);
		const auto [it, fresh] = left.try_emplace(p, nodes.at(p).shape);
		it->second.set(v3s16(c.X & 15, c.Y & 15, c.Z & 15), false);
	}
	for (const auto &[p, s] : left) {
		if (!s.empty()) {
			map.setShape(p, s); // (as a carve leaves it)
			continue;
		}
		// all of it fallen: its drops where it was, to be picked up (F held gathers them)
		const MapNode n = map.getNode(p);
		interact::scatter(*world.env, p, interact::drops(ndef, world.items.get(), n));
		map.removeNodeWithEvent(p);
	}
	actionstream << "cut: " << fallen.size() << " sixteenths fell round a carve at " << box.min.X / 16 << ","
			<< box.min.Y / 16 << "," << box.min.Z / 16 << std::endl;
}

namespace {

Read read(Map &map, const NodeDefManager &ndef, v3s16 p)
{
	bool valid;
	const MapNode n = map.getNode(p, &valid);
	if (!valid || n.getContent() == CONTENT_IGNORE)
		return { crumble::Kind::FIXED };
	const ContentFeatures &f = ndef.get(n);
	if (f.buildable_to || !f.walkable || f.liquid_type != LIQUID_NONE)
		return { crumble::Kind::EMPTY };
	const shape::Shape *s = map.getShape(p);
	// whole, what's drawn as itself, or someone's build: holds what touches it
	if (!s || !blocks::carvable(f) || !map.getPlaced(p).empty())
		return { crumble::Kind::FIXED };
	return { f.loose ? crumble::Kind::LOOSE : crumble::Kind::CUT, *s };
}

} // namespace

} // namespace cut
