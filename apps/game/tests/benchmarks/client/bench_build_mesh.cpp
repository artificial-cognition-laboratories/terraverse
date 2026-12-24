// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/benchmarks/perf.h"

#include "tests/unit/mesh_gamedef.h"
#include "src/client/render/map/mesh/collector.h"
#include "src/client/render/map/mesh/content_mapblock.h"

/*
	What meshing a block built at quarters costs (sprint 202): a floor of stone over the whole block, laid on the metre
	grid as whole blocks, and laid half a metre up by parts, so every node of it is cut in two (its upper half one
	node, its lower half the next): the floor a camp is built on, on land that lies off the grid. The cut floor held
	as quarters (as it's kept now) and as every sixteenth (as it was), and the shapes copied into a mesh's input, as
	each mesh copies them (QueuedMeshUpdate::fill).
*/
namespace {

struct Floor
{
	MeshMakeData data;
	size_t vertices = 0;
};

void meshed(MeshMakeData &data, size_t &vertices)
{
	MeshCollector col{ {} };
	MapblockMeshGenerator(&data, &col).generate();
	vertices = 0;
	for (auto &layer : col.prebuffers)
		for (auto &buf : layer)
			vertices += buf.vertices.size();
}

enum class Held { Whole, Quarters, Sixteenths };

// The block: stone to y 4, its floor at y 5, whole (on the grid) or its lower half (half a metre up: the cut ground
// under it taken, so the node under it whole), its shape held as quarters or as sixteenths.
void lay(MeshMakeData &data, content_t stone, Held held)
{
	const s16 N = 16, M = 2;
	data.m_smooth_lighting = true;
	data.m_enable_water_reflections = false;
	data.m_blockpos = { 0, 0, 0 };
	shape::Shape lower = shape::Shape::ofQuarters(0x00000000FFFFFFFFull);
	if (held == Held::Sixteenths) {
		lower.set({ 0, 0, 0 }, false);
		lower.set({ 0, 0, 0 }, true); // (the same, held at sixteenths)
	}
	for (s16 x = -M; x < N + M; x++)
		for (s16 z = -M; z < N + M; z++)
			for (s16 y = -M; y < N + M; y++) {
				data.m_vmanip.setNode({ x, y, z }, { content_t(y <= 5 ? stone : CONTENT_AIR), 0, 0 });
				if (y == 5 && held != Held::Whole)
					data.m_shapes.emplace(v3s16(x, y, z), lower);
			}
}
} // namespace

BENCH("build: a floor half a metre off the grid, meshed, against the same on it")
{
	MockGameDef gamedef;
	const content_t stone = gamedef.addSimpleNode("stone", 13, false);
	gamedef.finalize();

	for (const auto &[held, key] : { std::pair{ Held::Whole, "build.mesh.whole" }, std::pair{ Held::Quarters, "build.mesh.quarters" },
			std::pair{ Held::Sixteenths, "build.mesh.sixteenths" } }) {
		MeshMakeData data{ gamedef.ndef(), 16, MeshGrid{ 1 } };
		lay(data, stone, held);
		size_t vertices = 0;
		perf::measure(key, [&] { meshed(data, vertices); }, { .unit = "block" });
		CHECK(vertices > 0);
	}

	// a block's shapes copied into a mesh's input, as each mesh is made (QueuedMeshUpdate::fill): 256 of them
	for (const auto &[held, key] : { std::pair{ Held::Quarters, "build.copy.quarters" }, std::pair{ Held::Sixteenths, "build.copy.sixteenths" } }) {
		MeshMakeData data{ gamedef.ndef(), 16, MeshGrid{ 1 } };
		lay(data, stone, held);
		const auto shapes = data.m_shapes;
		perf::measure(key, [&] {
			std::unordered_map<v3s16, shape::Shape> copy;
			for (const auto &[p, s] : shapes)
				copy.emplace(p, s);
			perf::keep(copy.size());
		}, { .unit = "block" });
	}
}
