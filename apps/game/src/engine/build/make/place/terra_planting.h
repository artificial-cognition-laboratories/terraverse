// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/build/make/place/terra_flora.h"
#include "src/engine/build/make/place/terra_tree.h"
#include "src/engine/build/make/place/terra_standing.h"
#include "src/engine/build/make/place/terra_sward.h"
#include "src/engine/runtime/game/crops/crops.h"
#include <functional>
#include <optional>
#include <unordered_map>

struct BlockMakeData;

/*
	The generator's planting: each chunk places every plant that reaches
	into it, whichever chunk its foot stands in, and writes only its own
	nodes. A plant is a function of its column (terra::standing), so the
	chunks either side of a seam grow it alike and it comes out whole in
	whatever order they're made. Nothing reaches further than
	flora::MOST_REACH blocks from its foot, and past the chunk a column is
	read only at a tree's spot (a column costs as much as the chunk's own).

	A small plant is a sprig at its foot (sprig::Sprig): the client grows
	and draws it. A tree's wood is blocks (terra::place), its crown a sprig
	(Sprig::CROWN) at the foot of its trunk. Where grass grows (terra::sward,
	sprint 170), each of the chunk's own ground nodes keeps a few wild plants
	on its quarter grid (plot::Plot, sprint 171: crops.json's wild ones, as
	thick as the grass), under whatever else stands there.
*/
namespace terra {

class Planting
{
public:
	// A column's land as planting reads it: its world, its forest and the column.
	struct Land
	{
		const terragen::World &world;
		const flora::Forest &forest;
		terra::Column column; // (its own: one read past the chunk is made on the spot, and a reference to it dangled)
		int32_t x, z; // where it is on the planet, whatever's loaded (planet::Atlas::Spot): what's chosen there is by these
	};
	// The land at (x, z); `own`: a column of the chunk (else read past it). None at a seam.
	using LandAt = std::function<std::optional<Land>(s16 x, s16 z, bool own)>;
	// Whether (x, z) is one of terragen's tree spots: past the chunk, only these are read.
	using TreeSpot = std::function<bool(s16 x, s16 z)>;

	struct Opts
	{
		const NodeDefManager *ndef;
		LandAt land;
		TreeSpot spot;
		const crops::Crops &crops; // what grows wild on the quarter grid
		content_t soil; // the generator's soil (mapgen_soil): only a column topped with it is turf; sand, gravel and bare rock aren't
	};
	explicit Planting(Opts opts);

	// The chunk between `lo` and `hi`'s plants, into `vm` and `data`'s sprigs, plots, shapes and rises.
	void plant(BlockMakeData &data, MMVManip &vm, v3s16 lo, v3s16 hi);

private:
	Opts o;
	PlantBlocks m_blocks;
	tree::Blocks m_tree; // a tree's logs and leaves, while trees are blocks (terra_tree.h)
	// What a column grows, worked out once: a chunk plants its neighbours' plants too, and the chunks over a
	// column all ask. A cache, not a store.
	struct Foot
	{
		bool known;  // there's land here (not a seam)
		s16 height;
		s8 rise; // sixteenths the ground stands over that block's face (terra::Column::rise)
		const flora::Forest *forest; // none: nothing grows
		u32 seed; // the forest's world's
		std::optional<Standing> standing;
		bool grassed; // its grass worked out: only for a column read as a chunk's own (a neighbour's tree spot isn't)
		std::optional<Grass> grass;
		bool soil; // turf a herb takes in: soil over the rock, open to the sky (only a chunk's own)
		crops::Crops::Place place; // its climate and light, for what grows wild (only a chunk's own)
	};
	// The chunk's own ground nodes' wild plants, into `data`'s plots (sprint 171; sprint 170's swards no more).
	void grass(BlockMakeData &data, v3s16 lo, v3s16 hi);
	const Foot &footAt(s16 x, s16 z, bool own);
	// The quarter turn that faces a plant's +x down its slope (mirrored or not): toward the lowest column beside it.
	bool flat(s16 x, s16 z, s16 height, v3s16 lo, v3s16 hi);
	int downhill(s16 x, s16 z, bool mirror, v3s16 lo, v3s16 hi);
	std::unordered_map<u32, Foot> m_feet;
};

} // namespace terra
