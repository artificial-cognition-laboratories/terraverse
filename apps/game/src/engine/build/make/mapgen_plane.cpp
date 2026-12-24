// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/make/mapgen_plane.h"
#include "src/engine/build/make/mapgen_terra.h" // terraBlocks
#include "library/platform/error/error.h"
#include "library/platform/trace/trace.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/build/make/legacy/mg_biome.h"
#include "src/engine/build/make/legacy/mg_decoration.h"
#include "src/engine/build/make/legacy/mg_ore.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/runtime/state/map/voxel/voxel.h"
#include <cmath>

using namespace terragen;

namespace {
WorldCode decodePlane(const std::string &code);
std::array<int64_t, 3> placeVector(fix latitude, fix longitude);
double real(fix v) { return (double)v / ONE; }
} // namespace

void MapgenPlaneParams::readParams(const Settings *settings)
{
	settings->getNoEx("mgplane_code", code);
}

void MapgenPlaneParams::writeParams(Settings *settings) const
{
	settings->set("mgplane_code", code);
}

MapgenPlane::MapgenPlane(MapgenPlaneParams *params, EmergeParams *emerge) :
	MapgenBasic(MAPGEN_PLANE, params, emerge),
	m_code(decodePlane(params->code)),
	m_plane(*m_code.plane),
	m_bottom(params->water_level - m_plane.depth()),
	m_blocks(terraBlocks(m_bmgr, ndef)),
	c_bedrock(ndef->getId("mapgen_bedrock")),
	m_species(params->species),
	m_at(placeVector(m_plane.latitude, m_plane.longitude)),
	// east is the same latitude a quarter turn on; north a quarter turn up its meridian
	m_east(placeVector(0, m_plane.longitude + HALF_PI)),
	m_north(placeVector(m_plane.latitude + HALF_PI, m_plane.longitude)),
	m_radius(std::llround(m_code.size / (2 * M_PI))),
	// hills as the code's land settings say: half the hills' height over the sea at the default share of
	// land (a planet's quarter is an arena's most), lifted or drowned by it; mountains make
	// them tall, roughness close and broken
	m_hills((0.5 + (real(m_code.land) - 0.25) * 1.6) * (4 + real(m_code.mountains) * 40), 4 + real(m_code.mountains) * 40,
			v3f(1, 1, 1) * (float)(48 + (1 - real(m_code.roughness)) * 144), 5, 5,
			0.35f + (float)real(m_code.roughness) * 0.3f, 2.0f)
{
	if (c_bedrock == CONTENT_IGNORE)
		throw BaseException("mapgen plane: the game has no 'mapgen_bedrock' alias");
	if (m_plane.land == PlaneLand::Terrain) {
		if (!m_species)
			throw BaseException("mapgen plane: made before the world's plant species were known");
		m_world = worldFor(m_code);
		m_columns = std::make_unique<terra::Columns>(*m_world, m_blocks, water_level, 0);
		m_forest = std::make_unique<flora::Forest>(m_code.seed_hash, *m_species);
		m_crops = std::make_unique<crops::Crops>(crops::Crops::boot(crops::Crops::shipped()));
		m_planting = std::make_unique<terra::Planting>(terra::Planting::Opts{
				.ndef = ndef,
				.land = [this](s16 x, s16 z, bool) { return plantingLand(x, z); },
				.spot = [this](s16 x, s16 z) { return m_plane.holds(x, z) && m_world->treeSpot(placeAt(x, z)); },
				.crops = *m_crops,
				.soil = m_blocks.soil,
		});
	}
	m_ground.resize((size_t)csize.X * csize.Z);
}

MapgenPlane::~MapgenPlane() = default;

Place MapgenPlane::placeAt(s16 x, s16 z) const
{
	return placeOf(m_at[0] * m_radius + m_east[0] * x + m_north[0] * z, m_at[1] * m_radius + m_east[1] * x + m_north[1] * z,
			m_at[2] * m_radius + m_east[2] * x + m_north[2] * z);
}

std::optional<MapgenPlane::Ground> MapgenPlane::groundAt(s16 x, s16 z) const
{
	if (!m_plane.holds(x, z))
		return std::nullopt;
	if (m_plane.land == PlaneLand::Terrain) {
		const terra::Column c = m_columns->atPlace(placeAt(x, z));
		return Ground{ c, std::max(c.height, m_bottom), std::max(c.water, m_bottom), c.biome };
	}
	const s32 height = std::max<s32>(m_bottom, water_level + (s32)std::floor(NoiseFractal2D(&m_hills, x, z, seed)));
	return Ground{ std::nullopt, height, std::max<s32>(height, water_level), height <= water_level ? terragen::Biome::Beach : terragen::Biome::Grassland };
}

MapNode MapgenPlane::nodeAt(const Ground &g, s16 x, s16 y, s16 z) const
{
	if (y < m_bottom)
		return MapNode(CONTENT_AIR); // under the bedrock: nothing
	if (y == m_bottom)
		return MapNode(c_bedrock);
	if (g.column)
		return m_columns->node(*g.column, y);
	if (y > g.height)
		return MapNode(y <= g.water ? m_blocks.water : CONTENT_AIR);
	const terra::BiomeBlocks &b = m_blocks.biomes[(int)g.biome];
	const s32 below = g.height - y;
	if (below < b.depth_top)
		return MapNode(b.top);
	if (below < b.depth_top + b.depth_filler)
		return MapNode(b.filler == m_blocks.soil ? m_blocks.soils[0][0] : b.filler);
	return MapNode(m_blocks.stone);
}

void MapgenPlane::makeChunk(BlockMakeData *data)
{
	this->generating = true;
	this->vm = data->vmanip;
	this->ndef = data->nodedef;
	node_min = data->blockpos_min * MAP_BLOCKSIZE;
	node_max = (data->blockpos_max + v3s16(1, 1, 1)) * MAP_BLOCKSIZE - v3s16(1, 1, 1);
	full_node_min = (data->blockpos_min - 1) * MAP_BLOCKSIZE;
	full_node_max = (data->blockpos_max + 2) * MAP_BLOCKSIZE - v3s16(1, 1, 1);
	blockseed = getBlockSeed2(full_node_min, seed);

	{
		TF_ZONE("Plane: terrain");
		const v3s32 &em = vm->m_area.getExtent();
		size_t index = 0;
		for (s16 z = node_min.Z; z <= node_max.Z; z++)
			for (s16 x = node_min.X; x <= node_max.X; x++, index++) {
				const std::optional<Ground> &g = m_ground[index] = groundAt(x, z);
				biomemap[index] = m_bmgr->getByName(BIOME_NAMES[(int)(g ? g->biome : terragen::Biome::Grassland)])->index;
				heightmap[index] = g ? (s16)std::clamp<s32>(g->height, -MAX_MAP_GENERATION_LIMIT, MAX_MAP_GENERATION_LIMIT) : m_bottom;
				u32 vi = vm->m_area.index(x, node_min.Y - 1, z);
				for (s16 y = node_min.Y - 1; y <= node_max.Y + 1; y++) {
					if (vm->m_data[vi].getContent() == CONTENT_IGNORE)
						vm->m_data[vi] = g ? nodeAt(*g, x, y, z) : MapNode(CONTENT_AIR);
					VoxelArea::add_y(em, vi, 1);
				}
			}
	}
	{
		TF_ZONE("Plane: ores and decorations");
		if (flags & MG_ORES)
			m_emerge->oremgr->placeAllOres(this, blockseed, node_min, node_max);
		if (flags & MG_DECORATIONS)
			m_emerge->decomgr->placeAllDecos(this, blockseed, node_min, node_max);
	}
	if (m_planting) {
		TF_ZONE("Plane: planting");
		m_planting->plant(*data, *vm, node_min, node_max);
		// a tree by the edge leans its crown over it: past the edge is nothing, crowns and all
		size_t index = 0;
		for (s16 z = node_min.Z; z <= node_max.Z; z++)
			for (s16 x = node_min.X; x <= node_max.X; x++, index++)
				if (!m_ground[index])
					for (s16 y = node_min.Y; y <= node_max.Y; y++)
						vm->m_data[vm->m_area.index(x, y, z)] = MapNode(CONTENT_AIR);
	}
	{
		// where each column's ground stands in its top block, to a sixteenth (as a planet's: MapgenTerra::keepRises),
		// so the land's drawn smooth as the world model has it, not a block at a time (it had been left out: steps)
		TF_ZONE("Plane: rises");
		size_t index = 0;
		for (s16 z = node_min.Z; z <= node_max.Z; z++)
			for (s16 x = node_min.X; x <= node_max.X; x++, index++) {
				const std::optional<Ground> &g = m_ground[index];
				if (!g || !g->column || g->column->space || g->height <= m_bottom || g->height < node_min.Y || g->height > node_max.Y)
					continue;
				const v3s16 p(x, (s16)g->height, z);
				if (ndef->get(vm->getNodeNoExNoEmerge(p)).walkable)
					data->rises.emplace_back(p, g->column->rise);
			}
	}
	{
		TF_ZONE("Plane: dust, liquid and light");
		dustTopNodes();
		updateLiquid(&data->transforming_liquid, full_node_min, full_node_max);
		if (flags & MG_LIGHT)
			calcLighting(node_min - v3s16(0, 1, 0), node_max + v3s16(0, 1, 0), full_node_min, full_node_max, true);
	}
	this->generating = false;
}

std::optional<terra::Planting::Land> MapgenPlane::plantingLand(s16 x, s16 z) const
{
	if (!m_plane.holds(x, z))
		return std::nullopt; // past the edge: as a seam, no column
	return terra::Planting::Land{ *m_world, *m_forest, m_columns->atPlace(placeAt(x, z)), x, z };
}

int MapgenPlane::getGroundLevelAtPoint(v2s16 p)
{
	const std::optional<Ground> g = groundAt(p.X, p.Y);
	return g ? g->height : MAX_MAP_GENERATION_LIMIT;
}

int MapgenPlane::getSpawnLevelAtPoint(v2s16 p)
{
	const std::optional<Ground> g = groundAt(p.X, p.Y);
	if (!g || g->water > g->height)
		return MAX_MAP_GENERATION_LIMIT; // past the edge, or in water: no one spawns
	return g->height + 1;
}

namespace {

WorldCode decodePlane(const std::string &code)
{
	if (code.empty())
		throw BaseException("plane map generator: this world has no world code (mgplane_code in map_meta.txt)");
	try {
		WorldCode w = WorldCode::decode(code);
		if (!w.plane)
			throw BaseException("plane map generator: this world's code is a planet's, not a disc's or a cube's");
		return w;
	} catch (const err::Error &e) {
		throw BaseException(std::string("plane map generator: ") + e.headline());
	}
}

// A direction as a place's vector (PLACE_ONE long)
std::array<int64_t, 3> placeVector(fix latitude, fix longitude)
{
	const Place p(dirAt(latitude, longitude));
	return { p.x, p.y, p.z };
}

} // namespace
