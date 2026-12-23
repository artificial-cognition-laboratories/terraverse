// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/species/species.h"
#include "tests/unit/unit.h"

#include "src/client/views/game/far/bake/baked.h"
#include "src/client/views/game/far/land/mesh.h"
#include "src/client/views/game/far/land/plant_merge.h"
#include "src/client/views/game/far/land/faces.h"
#include "src/engine/build/make/surface/terrain.h"
#include "src/engine/build/make/surface/tiling.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/log.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include <cmath>
#include <cstdlib>
#include <unordered_set>

using namespace far;

/*
	What a far tile's crowns cost to draw (2026-12-23): real tiles of a real world at each level, each crown's voxel
	faces against the quads its mesh draws them as (far/land/plant_merge.h). A measure, not a check: set FAR_CROWNS=1
	(FAR_CROWNS_CODE, a world code; FAR_CROWNS_PLACES, places round the planet, 8) and read its FARCROWNS lines.
*/
namespace {

constexpr s32 COARSEST = 6;
// The tile under `point` and its neighbours at each level (as TestFarCost's)
std::vector<TileKey> around(const Tiling &tiling, const Tiling::Vec &point);
// A tile's crown voxels' faces open to the air: what's drawn without merging
size_t facesOf(const Tile &tile);
// The fewest quads its faces could be: merged by place alone (`coloured`: and their voxels' colours), light and
// normals ignored
size_t boundOf(const Tile &tile, bool coloured);

} // namespace

TEST_CASE("FarCrowns: a far tile's crown faces against its quads, measured when FAR_CROWNS is set")
{
	if (!std::getenv("FAR_CROWNS")) {
		infostream << "TestFarCrowns: a measure; set FAR_CROWNS=1 to run it" << std::endl;
		return;
	}
	const Baked b = Baked::load("terraverse");
	const char *code = std::getenv("FAR_CROWNS_CODE") ? std::getenv("FAR_CROWNS_CODE") : "TF30.Z3E3cTNyZnc.BAKAqoCAAWZAgICAgICAgICCVQ";
	terragen::Atlas::Params params = terragen::Atlas::standard(terragen::WorldCode::decode(code).size / (2 * M_PI));
	params.height = 256;
	const planet::Atlas atlas(params);
	const Horizon h{ code, 1, b.content, terragen::shippedTuning(), species::preview() };
	const std::string shapes = fs::TempPath() + DIR_DELIM "far-crowns-shapes";
	fs::RecursiveDelete(shapes);
	const Generator gen(h, atlas, planet::Atlas::HOME, shapes);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	const double sea = params.radius + h.water_level + 1;
	const int places = std::getenv("FAR_CROWNS_PLACES") ? std::atoi(std::getenv("FAR_CROWNS_PLACES")) : 8;
	std::vector<size_t> faces(COARSEST + 1), quads(COARSEST + 1), tiles(COARSEST + 1), shape(COARSEST + 1), colour(COARSEST + 1);
	std::unordered_set<int64_t> seen;
	for (int p = 0; p < places; p++) {
		const double a = 0.05 + p * 0.37;
		for (const TileKey &key : around(tiling, { sea * std::cos(a), 0, sea * std::sin(a) })) {
			const int64_t id = (((int64_t)key.level * 4096 + key.face) * 65536 + key.x) * 65536 + key.z;
			if (!seen.insert(id).second)
				continue;
			const Tile tile = gen.build(key);
			if (tile.plants.empty())
				continue;
			const Mesh m = plantMesh(tile, Palette{});
			size_t q = 0;
			for (const Mesh::Part &part : m.parts)
				q += part.vertices.size() / 4;
			faces[key.level] += facesOf(tile);
			shape[key.level] += boundOf(tile, false);
			colour[key.level] += boundOf(tile, true);
			quads[key.level] += q;
			tiles[key.level]++;
		}
	}
	for (s32 l = 0; l <= COARSEST; l++)
		if (tiles[l])
			actionstream << "FARCROWNS level " << l << ": " << tiles[l] << " tiles, " << faces[l] / tiles[l]
					   << " faces a tile, drawn as " << quads[l] / tiles[l] << " quads ("
					   << (int)std::lround(100.0 * quads[l] / std::max<size_t>(faces[l], 1)) << "%); merged by place alone "
					   << (int)std::lround(100.0 * shape[l] / std::max<size_t>(faces[l], 1)) << "%, by place and colour "
					   << (int)std::lround(100.0 * colour[l] / std::max<size_t>(faces[l], 1)) << "%" << std::endl;
}

namespace {

std::vector<TileKey> around(const Tiling &tiling, const Tiling::Vec &point)
{
	const auto away = [&](const TileKey &k) {
		const Tiling::Vec m = tiling.middle(k);
		return std::hypot(m.x - point.x, m.y - point.y, m.z - point.z);
	};
	TileKey under = *std::min_element(tiling.roots().begin(), tiling.roots().end(),
			[&](const TileKey &a, const TileKey &b) { return away(a) < away(b); });
	std::vector<TileKey> out;
	const auto child = [](const TileKey &k, s32 c) { return TileKey{ k.level - 1, k.x * 2 + (c & 1), k.z * 2 + (c >> 1), k.face }; };
	while (under.level > 0) {
		TileKey best = child(under, 0);
		for (s32 c = 1; c < 4; c++)
			if (away(child(under, c)) < away(best))
				best = child(under, c);
		under = best;
		if (under.level <= COARSEST)
			for (s32 dz = -1; dz <= 1; dz++)
				for (s32 dx = -1; dx <= 1; dx++) {
					const TileKey k{ under.level, under.x + dx, under.z + dz, under.face };
					if (k.x >= 0 && k.z >= 0 && tiling.within(k))
						out.push_back(k);
				}
	}
	return out;
}

size_t facesOf(const Tile &tile)
{
	const s32 cell = tile.key.cell();
	const auto key = [](s32 i, s32 j, s32 y) { return ((int64_t)(i + 2) * (TILE + 4) + (j + 2)) * ((int64_t)1 << 32) + (int64_t)(u32)y; };
	std::unordered_set<int64_t> taken;
	for (const PlantVoxel &v : tile.plants)
		taken.insert(key(v.i, v.j, v.y));
	size_t n = 0;
	for (const PlantVoxel &v : tile.plants) {
		if (v.i < 0 || v.i >= TILE || v.j < 0 || v.j >= TILE)
			continue;
		n += !taken.count(key(v.i, v.j, v.y + cell)) + !taken.count(key(v.i, v.j, v.y - cell));
		n += !taken.count(key(v.i + 1, v.j, v.y)) + !taken.count(key(v.i - 1, v.j, v.y));
		n += !taken.count(key(v.i, v.j + 1, v.y)) + !taken.count(key(v.i, v.j - 1, v.y));
	}
	return n;
}

size_t boundOf(const Tile &tile, bool coloured)
{
	const s32 cell = tile.key.cell();
	const auto key = [](s32 i, s32 j, s32 y) { return ((int64_t)(i + 2) * (TILE + 4) + (j + 2)) * ((int64_t)1 << 32) + (int64_t)(u32)y; };
	std::unordered_set<int64_t> taken;
	for (const PlantVoxel &v : tile.plants)
		taken.insert(key(v.i, v.j, v.y));
	faces::PlantMerge merge;
	static const s32 DI[6] = { 0, 0, 1, -1, 0, 0 }, DJ[6] = { 0, 0, 0, 0, 1, -1 }, DY[6] = { 1, -1, 0, 0, 0, 0 };
	for (const PlantVoxel &v : tile.plants) {
		if (v.i < 0 || v.i >= TILE || v.j < 0 || v.j >= TILE)
			continue;
		for (int f = 0; f < 6; f++)
			if (!taken.count(key(v.i + DI[f], v.j + DJ[f], v.y + DY[f] * cell)))
				merge.add({ .f = (Face)f, .i = v.i, .j = v.j, .y = v.y, .quarter = 0, .cell_at = 0, .floor = 0,
					.colour = coloured ? faces::rgb(v.colour) : video::SColorf(1, 1, 1, 1), .lit = 1 });
	}
	faces::Builder b;
	b.plant = true;
	merge.emit(b, cell);
	size_t q = 0;
	for (const Mesh::Part &part : b.mesh.parts)
		q += part.vertices.size() / 4;
	return q;
}

} // namespace
