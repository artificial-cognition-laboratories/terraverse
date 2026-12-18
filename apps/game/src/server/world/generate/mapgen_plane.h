// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/world/generate/mapgen.h"
#include "src/server/world/generate/land/terra_column.h"
#include "src/server/world/generate/place/terra_planting.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>


struct MapgenPlaneParams : public MapgenParams
{
	// The world code (planning/sprint-188-world-shapes.md): a disc's or a cube's,
	// written into map_meta.txt when the world is made.
	std::string code;

	void readParams(const Settings *settings);
	void writeParams(Settings *settings) const;
};

/*
	A world that isn't a planet (sprint 188): a bounded piece of flat land round
	the map's middle, one up (+y), bedrock its bottom, nothing past its edge
	(terragen::Plane). Its land is either the code's planet's, cut out at the
	plane's place and laid flat (each column the planet's column under it, by a
	tangent plane: trees, soil and water as terra's), or noise of the code's land
	settings (Luanti's layered noise: hills, a sea, grass). The engine's ores,
	decorations, dust and liquids run on top, as they do on a planet.

	No atlas: the map's own axes are the land's, and gravity, the sky and the
	body are the engine's flat ones.
*/
class MapgenPlane : public MapgenBasic
{
public:
	MapgenPlane(MapgenPlaneParams *params, EmergeParams *emerge);
	~MapgenPlane();

	virtual MapgenType getType() const { return MAPGEN_PLANE; }

	virtual void makeChunk(BlockMakeData *data);
	int getSpawnLevelAtPoint(v2s16 p);
	int getGroundLevelAtPoint(v2s16 p);

private:
	// A column's land: the planet's (a terra column), or the noise's (its height
	// alone); none past the edge.
	struct Ground
	{
		std::optional<terra::Column> column; // the planet's
		s32 height;                          // the top solid block
		s32 water;                           // the water's surface; == height when dry
		terragen::Biome biome;
	};
	std::optional<Ground> groundAt(s16 x, s16 z) const;
	MapNode nodeAt(const Ground &g, s16 x, s16 y, s16 z) const;
	// the planet's place under a column: the plane's place, out by (x, z) blocks on its tangent plane
	terragen::Place placeAt(s16 x, s16 z) const;
	std::optional<terra::Planting::Land> plantingLand(s16 x, s16 z) const;

	terragen::WorldCode m_code;
	terragen::Plane m_plane;
	s32 m_bottom; // the bedrock's y
	terra::Blocks m_blocks;
	content_t c_bedrock;
	// Terrain: the planet, its columns and its plants (made with the generator: one shared world)
	std::shared_ptr<const terragen::World> m_world;
	std::unique_ptr<terra::Columns> m_columns;
	std::shared_ptr<const flora::Table> m_species;
	std::unique_ptr<flora::Forest> m_forest;
	std::unique_ptr<crops::Crops> m_crops;
	std::unique_ptr<terra::Planting> m_planting;
	// the plane's place on the planet, east and north of it (PLACE_ONE), and the planet's radius (blocks)
	std::array<int64_t, 3> m_at, m_east, m_north;
	int64_t m_radius;
	// Noise: the land's height
	NoiseParams m_hills;

	std::vector<std::optional<Ground>> m_ground; // per column of the chunk (z outer, x inner)
};
