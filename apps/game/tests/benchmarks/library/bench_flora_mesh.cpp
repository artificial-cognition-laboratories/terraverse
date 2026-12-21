// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/benchmarks/perf.h"

#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include <vector>

using namespace flora;

/*
	What making the plants' voxel meshes costs (the catalogue's workers, sprint 138: three cores, a crown's finest
	seconds): every living lineage of TestFlora's world, grown in a jungle, meshed with voxel leaves at each grain,
	its wood thinned as the map's is and whole. A result is per plant.
*/

namespace {

const uint32_t WORLD = 0x7e22a; // TestFlora's

Site jungle()
{
	Site s;
	s.heat = terragen::ratio(70, 100);
	s.wet = terragen::ratio(75, 100);
	s.season = 0;
	s.depth = 4;
	return s;
}

std::vector<Grown> plants()
{
	std::vector<Grown> out;
	for (const Lineage &l : lineages(WORLD, (int)presets().size())) {
		const Traits t = traits(l, jungle());
		if (t.lives && !t.cover.on)
			out.push_back(grown(t, l.seed));
	}
	return out;
}

} // namespace

BENCH("flora: each lineage's voxel mesh, by grain")
{
	const std::vector<Grown> all = plants();
	REQUIRE(!all.empty());
	for (const mesh::Wood wood : { mesh::Wood::Thin, mesh::Wood::All })
		for (const int32_t grain : { 16, 8, 4, 2, 1 }) {
			mesh::Opts o;
			o.leaves = mesh::Leaves::Voxels;
			o.wood = wood;
			o.leaf_grain = grain;
			size_t quads = 0;
			perf::measure(std::string("flora.mesh.") + (wood == mesh::Wood::Thin ? "thin" : "whole") + ".grain" + std::to_string(grain), [&] {
				quads = 0;
				for (const Grown &g : all)
					quads += mesh::build(g.graph, o).quads.size();
			}, { .batch = all.size(), .unit = "plant", .epochs = grain >= 8 ? 3u : 5u });
			CHECK(quads > 0);
		}
}
