// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "tests/unit/mesh_gamedef.h"
#include "src/client/render/map/mesh/collector.h"
#include "src/client/render/map/mesh/content_mapblock.h"
#include <chrono>
#include <cmath>
#include <iostream>

/*
	What meshing a block of natural ground costs (the shovel's lag, sprint
	130): a block a slope runs diagonally across, the worst for its voxels
	(stairs both ways), meshed again and again as a dig does. A bench, not a
	test: it says how long, and only fails if the mesh is empty. Run it alone:
	--test-module BenchGroundMesh.
*/
class BenchGroundMesh : public TestBase {
public:
	BenchGroundMesh() { TestManager::registerTestModule(this); }
	const char *getName() { return "BenchGroundMesh"; }

	void runTests(IGameDef *gamedef);

	void benchDiagonalSlope();
};

static BenchGroundMesh g_test_instance;

void BenchGroundMesh::runTests(IGameDef *gamedef)
{
	TEST(benchDiagonalSlope);
}

void BenchGroundMesh::benchDiagonalSlope()
{
	MockGameDef gamedef;
	const content_t dirt = gamedef.addSimpleNode("dirt", 13, true);
	gamedef.finalize();

	const s16 N = 16, M = 6, MY = 32; // the block, and a margin round it (up and down: the field's reach)
	MeshMakeData data{ gamedef.ndef(), N, MeshGrid{ 1 } };
	data.m_generate_minimap = false;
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

	constexpr int RUNS = 20;
	size_t vertices = 0;
	const auto start = std::chrono::steady_clock::now();
	for (int i = 0; i < RUNS; i++) {
		MeshCollector col{ {} };
		MapblockMeshGenerator(&data, &col).generate();
		vertices = 0;
		for (auto &layer : col.prebuffers)
			for (auto &buf : layer)
				vertices += buf.vertices.size();
	}
	const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / RUNS;
	std::cout << "BenchGroundMesh: a diagonal slope's block, " << ms << " ms a mesh, " << vertices << " vertices" << std::endl;
	UASSERT(vertices > 0);
}
