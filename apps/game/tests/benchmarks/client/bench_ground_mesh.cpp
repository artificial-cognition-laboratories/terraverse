// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/benchmarks/perf.h"

#include "tests/unit/mesh_gamedef.h"
#include "src/client/render/map/mesh/collector.h"
#include "src/client/render/map/mesh/content_mapblock.h"

/*
	What meshing a block of natural ground costs (the shovel's lag, sprint 130): a block a slope runs diagonally
	across, the worst for its voxels (stairs both ways), meshed again as a dig does; and its ground's shape alone,
	every node's (what its heights are made of: march::Builder).
*/
BENCH("ground: a block a slope runs diagonally across")
{
	MockGameDef gamedef;
	const content_t dirt = gamedef.addSimpleNode("dirt", 13, true);
	gamedef.finalize();

	const s16 N = 16, M = 6, MY = 32; // the block, and a margin round it (up and down: the field's reach)
	MeshMakeData data{ gamedef.ndef(), N, MeshGrid{ 1 } };
	data.m_smooth_lighting = true;
	data.m_enable_water_reflections = false;
	data.m_blockpos = { 0, 0, 0 };
	for (s16 x = -M; x < N + M; x++)
		for (s16 z = -M; z < N + M; z++) {
			const s16 top = 4 + (x + z) / 4; // a block up every four across, both ways
			for (s16 y = -MY; y < N + MY; y++)
				data.m_vmanip.setNode({ x, y, z }, { content_t(y < top ? dirt : CONTENT_AIR), 0, 0 });
			data.m_rises[v3s16(x, top - 1, z)] = 0; // natural: one field
		}

	size_t vertices = 0;
	perf::measure("ground.mesh.slope", [&] {
		MeshCollector col{ {} };
		MapblockMeshGenerator(&data, &col).generate();
		vertices = 0;
		for (auto &layer : col.prebuffers)
			for (auto &buf : layer)
				vertices += buf.vertices.size();
	}, { .unit = "block" });
	CHECK(vertices > 0);

	size_t tops = 0;
	perf::measure("ground.shape.slope", [&] {
		MeshCollector col{ {} };
		MapblockMeshGenerator gen(&data, &col);
		tops = 0;
		for (s16 z = 0; z < N; z++)
			for (s16 y = 0; y < N; y++)
				for (s16 x = 0; x < N; x++)
					tops += gen.groundTopAt({ x, y, z }) != nullptr;
	}, { .unit = "block" });
	CHECK(tops > 0);
}
