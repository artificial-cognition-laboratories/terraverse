// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "tests/unit/mesh_gamedef.h"
#include "src/client/render/map/mesh/coarsen.h"
#include "src/client/render/map/mesh/collector.h"
#include "src/client/render/map/mesh/content_mapblock.h"
#include <chrono>
#include <cmath>
#include <iostream>
#include <random>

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
	void testLevelsAreCoarsened();

	void benchDiagonalSlope();
};

static BenchGroundMesh g_test_instance;

void BenchGroundMesh::runTests(IGameDef *gamedef)
{
	TEST(testLevelsAreCoarsened);
	TEST(benchDiagonalSlope);
}

// The heights' levels (detail::eachLevel, made from each other) are exactly the mesher's (detail::coarsen, each from
// the finest), on tops of every kind of roughness
void BenchGroundMesh::testLevelsAreCoarsened()
{
	std::mt19937 rng(135);
	for (int run = 0; run < 2000; run++) {
		ground::Top t{};
		const int spread = 1 + run % 32;
		for (int i = 0; i < ground::STEPS; i++)
			for (int j = 0; j < ground::STEPS; j++) {
				t.cells[i][j] = u8(std::min<int>(2 * ground::STEPS, rng() % (spread + 1) + (run % 5) * 3));
				t.surface[i][j] = rng() % 7 != 0;
			}
		int seen = 0;
		detail::eachLevel(t, 5, [&](int k, int i, int j, int h) {
			const int g = 1 << k;
			const ground::Top c = k > 0 ? detail::coarsen(t, g) : t;
			UASSERT(c.surface[i * g][j * g]);
			UASSERTEQ(int, h, c.cells[i * g][j * g]);
			seen++;
		});
		UASSERT(seen > 0);
	}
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

	// and its ground's shape alone, every node's (what its heights are made of: march::Builder)
	size_t tops = 0;
	const auto shaped = std::chrono::steady_clock::now();
	for (int i = 0; i < RUNS; i++) {
		MeshCollector col{ {} };
		MapblockMeshGenerator gen(&data, &col);
		tops = 0;
		for (s16 z = 0; z < N; z++)
			for (s16 y = 0; y < N; y++)
				for (s16 x = 0; x < N; x++)
					tops += gen.groundTopAt({ x, y, z }) != nullptr;
	}
	const double shape_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - shaped).count() / RUNS;
	std::cout << "BenchGroundMesh: its ground's shape, " << shape_ms << " ms a block, " << tops << " tops" << std::endl;
	UASSERT(tops > 0);
}
