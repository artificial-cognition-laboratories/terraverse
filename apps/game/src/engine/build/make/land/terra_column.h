// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <array>

#include "library/platform/base/irrlichttypes.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include <optional>
#include <vector>

/*
	What the terra generator puts in a column, decided once: its ground,
	soil, water and ice, as blocks. The generator fills chunks from it, and
	the far view draws the columns it hasn't loaded from it, so the two can't
	disagree. Pure: content ids in, no map or node definitions.
*/
namespace terra {

// How a biome's soil lies (sprint 194): as it weathered (terragen's), or laid by wind and water as sand or gravel
// (a beach, a dune, a desert, the deep sea's floor) from the same rock
enum class Laid : u8 { Weathered, Sand, Gravel, Count };

// The blocks the game gives one terragen biome (biomes.json).
struct BiomeBlocks
{
	content_t top, filler, riverbed, water_top;
	s16 depth_top, depth_filler, depth_riverbed, depth_water_top;
	u8 cover = 0; // what grows on its soil's top (1 + its index in Blocks::covers), 0 nothing
	Laid laid = Laid::Weathered;
};

// A soil block for every rock and stoniness: by the rock its grains weathered from (soilRock), and how stony
using Soils = std::array<std::array<content_t, terragen::SOIL_STONY>, (int)terragen::Rock::Count>;

// Every block the generator places, by role.
struct Blocks
{
	BiomeBlocks biomes[(int)terragen::Biome::Count];
	content_t stone, water, lava, placer;
	// the column's soil, where a biome's filler or riverbed names it (what
	// "mapgen_soil" is): the generator puts the kind it is in its place
	content_t soil;
	// the kinds (sprint 111): by what the grains came from and how stony;
	// each one's param2 is its fine earth (terragen::soilIndex)
	Soils soils;
	// the same under each cover a biome grows on them (grass, dry grass, tundra...), by BiomeBlocks::cover − 1
	std::vector<Soils> covers;
	content_t rock[(int)terragen::Rock::Count];
	content_t ore[(int)terragen::Ore::Count]; // [None] is CONTENT_IGNORE
};

struct Column
{
	bool space;     // no place (seam between tiles): nothing at all
	terragen::Place at; // its place on the planet (not space)
	terragen::Biome biome;
	terragen::Ground ground; // terragen's column (not space): for what grows here
	s32 height;     // the top solid block, absolute y
	// sixteenths its ground stands over that block's face (−8..7, sprint 128:
	// terragen::Ground::rise), kept with the block as ground::Rises
	s32 rise = 0;
	s32 water;      // the water (or lava) surface; == height when dry
	bool lava;      // the surface liquid is lava
	bool water_above; // under a sea, lake or river (not lava)
	// the water table: a cave under it holds water, not air (sprint 122): by a
	// river, under its water's level, so a cave opening on its channel is full
	// already. Nothing (INT32_MIN) away from water.
	s32 table = INT32_MIN;
	std::optional<terragen::Strata> strata; // not space
	s32 soil;       // soil depth: rock begins this far under the surface
	terragen::Soil made_of; // what the column's soil is made of (terragen::World::soil)
	s32 soil_top;   // the y of its first block: layers count down from it

	// the soil the surface is painted with: `top` down to (not including)
	// top_end, the filler down to filler_end
	content_t top;
	s32 top_end, filler_end;
	// a frozen sea: water above ice_end (and above the ground) is the
	// biome's water_top; ice_end is water_level when nothing freezes
	s32 ice_end;
};

class Columns
{
public:
	// The columns of one body (its index in the world's, what a store of them is
	// kept by): each the world model's column at its place on the body, poles and
	// all. Where a place is (an atlas's storage, a plane's) is the caller's.
	Columns(const terragen::World &world, const Blocks &blocks, s16 water_level, int body);
	int body() const { return m_body; }
	const terragen::World &world() const { return m_world; }

	const Blocks &blocks() const { return m_blocks; }
	s16 waterLevel() const { return m_water_level; }

	// The column at a place: an atlas's nodes are built from their place
	// (planet::Atlas::place), node by node.
	Column atPlace(const terragen::Place &place) const;
	// A column of no world: air, for storage that isn't a place.
	Column nothing() const;

	// The block the generator leaves at height y of column `c`: rock, ore
	// and caves below the soil, the soil painted over it, water (frozen at
	// the top of a cold sea) and air above. Before decorations, dust and the
	// game's own planting. What varies block to block is read at the block's
	// point in the planet (terragen::World::solid).
	MapNode node(const Column &c, s32 y) const;

private:
	// a block of the column's soil, `below` blocks under its first
	MapNode soilNode(const Column &c, s32 below) const;

	const terragen::World &m_world;
	int m_body;
	Blocks m_blocks;
	s16 m_water_level;
};

} // namespace terra
