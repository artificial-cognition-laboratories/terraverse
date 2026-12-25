// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include "library/universe/worlds/sim/flora/sprig/sprig.h"
#include "src/engine/build/make/place/terra_standing.h"
#include "library/universe/form/shape/shape.h"
#include <functional>
#include <map>

class MMVManip;
class NodeDefManager;

/*
	Plants in the map: a tree's wood (flora::Grown::wood, its thick beams)
	cut into the game's plant blocks at sixteenths, what's mined. Each node
	is the part most of it is, cut to the sixteenths its beams fill, and
	coloured its lineage's (param2: an index into the plant blocks'
	palette); its leaves in quarter blocks round it (terra_leaves.h,
	2026-12-24). Its twigs, flowers and fruit aren't blocks: the client
	draws them, from the sprig at its foot (sprig::Sprig::CROWN).
*/
namespace terra {

// The game's plant blocks, by flora::Part. Throws if the game lacks one.
struct PlantBlocks
{
	content_t wood, leaf, flesh, flower;
	content_t growth; // a small plant's foot: the plant's a sprig, drawn by the client
	content_t of(flora::Part part) const;
};
PlantBlocks plantBlocks(const NodeDefManager *ndef);

// The plant blocks' palette: 256 colours (also drawn into the engine's tf_flora_palette.png by apps/game/scripts/bake/flora-palette.py).
u32 paletteColour(u8 index);
u8 paletteIndex(u32 rgb);

// Where a plant may put a node: (x, y, z) is open. Whole nodes only; shapes beside.
using Open = std::function<bool(v3s16)>;

// `plant`'s wood at `foot` (the node over the ground), stood as `pose` says (turned, mirrored, on its rise):
// its part between the nodes `lo` and `hi`, where `open` lets it.
// The nodes a plant's wood fills (what place() cuts into the map), from its foot node, turned and mirrored as it stands.
std::vector<v3s16> woodNodes(const flora::Grown &plant, int turn, bool mirror);

// `plant`'s wood stood at `foot` as `pose` says, every node of it as place() cuts it (a whole one whole), wherever it
// reaches: what it was before anyone cut it (sprint 152: a trunk's judged against it).
std::map<v3s16, shape::Shape> woodShapes(const flora::Grown &plant, v3s16 foot, const sprig::Sprig &pose);

// One of a plant's beams stood as `pose` says (sprint 156: a felled tree collides as them): its ends' middles
// and its half-width as place() cuts it, in sixteenths from its foot node's least corner; whether the map holds it
// (thick enough to be the world's) or it's only drawn (a twig, among its leaves).
struct Stood
{
	v3f from, to;
	float half;
	bool world;
};
std::vector<Stood> stoodBeams(const flora::Grown &plant, const sprig::Sprig &pose);

void place(const flora::Grown &plant, const flora::Colours &colours, v3s16 foot, const sprig::Sprig &pose, v3s16 lo, v3s16 hi,
		const PlantBlocks &blocks, MMVManip &vm, const Open &open, std::map<v3s16, shape::Shape> &shapes);

} // namespace terra
