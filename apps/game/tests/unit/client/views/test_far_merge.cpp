// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/client/views/game/far/bake/palette.h"
#include "src/client/views/game/far/land/mesh.h"
#include "library/platform/base/constants.h"

using namespace far;

/*
	A far tile's crown faces merged (far/land/plant_merge.h): faces alike side by side drawn as one quad, the same
	surface as before, far fewer of them.
*/

namespace {

// A tile at the finest level, flat ground, a slab of one crown `side` × `side` voxels one high, from cell (at, at)
Tile slab(s32 side, s16 at = 1)
{
	Tile t;
	t.key = { 0, 0, 0, 0 };
	t.cells.resize((size_t)(TILE + 2) * (TILE + 2));
	for (s16 j = at; j < at + side; j++)
		for (s16 i = at; i < at + side; i++)
			t.plants.push_back({ i, j, 10, 0x3a7d2c, PlantVoxel::Of::Crown });
	return t;
}

struct Counted
{
	size_t quads = 0, up = 0;
	float up_area = 0; // blocks², of the faces facing up
};
Counted count(const Mesh &mesh)
{
	Counted c;
	for (const Mesh::Part &p : mesh.parts)
		for (size_t k = 0; k + 3 < p.vertices.size(); k += 4) {
			c.quads++;
			if (p.vertices[k].Normal.Y > 0.99f) {
				c.up++;
				const v3f a = p.vertices[k].Pos / BS, b = p.vertices[k + 2].Pos / BS;
				c.up_area += std::abs((b.X - a.X) * (b.Z - a.Z));
			}
		}
	return c;
}

} // namespace

TEST_CASE("far crowns: a slab's top is one quad, its whole area")
{
	const Tile tile = slab(6);
	const Counted merged = count(plantMesh(tile, Palette{}));
	CHECK(merged.up == 1);
	CHECK(merged.up_area == doctest::Approx(36));
	// unmerged, a face a voxel: 36 tops, 36 bottoms, 24 sides
	CHECK(merged.quads < 96 / 2);
}

TEST_CASE("far crowns: faces merge only within their block (each block's drawn and tested alone)")
{
	// cells 4..9 cross the blocks' edge at 8 each way: a top in each of the four, the same area
	const Counted merged = count(plantMesh(slab(6, 4), Palette{}));
	CHECK(merged.up == 4);
	CHECK(merged.up_area == doctest::Approx(36));
}

TEST_CASE("far crowns: every quad wound outward, as its face's normal (they're drawn backface-culled)")
{
	// a lumpy crown, so merged and lone quads both: a slab with a voxel on top
	Tile tile = slab(6);
	PlantVoxel top = tile.plants.front();
	top.y += 1;
	tile.plants.push_back(top);
	int outward = 0, inward = 0;
	for (const Mesh::Part &part : plantMesh(tile, Palette{}).parts)
		for (size_t t = 0; t + 2 < part.indices.size(); t += 3) {
			const Vertex &a = part.vertices[part.indices[t]], &b = part.vertices[part.indices[t + 1]],
						 &c = part.vertices[part.indices[t + 2]];
			const v3f n = (b.Pos - a.Pos).crossProduct(c.Pos - a.Pos);
			(n.dotProduct(a.Normal + b.Normal + c.Normal) > 0 ? outward : inward)++;
		}
	MESSAGE("outward ", outward, ", inward ", inward);
	CHECK(outward + inward > 0);
	CHECK((outward == 0 || inward == 0)); // one way round, every one
}
