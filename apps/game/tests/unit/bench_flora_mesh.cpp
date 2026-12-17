// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <iostream>

using namespace flora;

/*
	What making the plants' voxel meshes costs (the catalogue's workers, sprint 138: three cores, a crown's finest
	seconds): every lineage's crown and whole plant at each grain, timed, and a fingerprint of every quad made, so a
	faster builder can be held to making exactly the same. A bench, not a test: it fails only if nothing's made. Run it
	alone: --test-module BenchFloraMesh.
*/
class BenchFloraMesh : public TestBase {
public:
	BenchFloraMesh() { TestManager::registerTestModule(this); }
	const char *getName() { return "BenchFloraMesh"; }

	void runTests(IGameDef *gamedef);
	void benchVoxels();
	void benchParts();
};

static BenchFloraMesh g_test_instance;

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

u64 fnv(u64 h, const void *data, size_t n)
{
	const unsigned char *p = (const unsigned char *)data;
	for (size_t i = 0; i < n; i++)
		h = (h ^ p[i]) * 1099511628211ull;
	return h;
}

} // namespace

void BenchFloraMesh::runTests(IGameDef *gamedef)
{
	TEST(benchVoxels);
	TEST(benchParts);
}

// What a near crown costs, by what its quads are of (sprint 140): each preset's crown as the catalogue makes it (its
// wood the map's but what's thinner), at sixteenths, eighths and quarters, in vertices (four a quad).
void BenchFloraMesh::benchParts()
{
	size_t total = 0;
	for (const Lineage &l : lineages(WORLD, (int)presets().size())) {
		const Traits t = traits(l, jungle());
		if (!t.lives || t.cover.on)
			continue;
		const Grown g = grown(t, l.seed);
		std::cout << "BenchFloraMesh: " << presets()[l.preset].id;
		for (const int32_t grain : { 16, 8, 4 }) {
			mesh::Opts o;
			o.leaves = mesh::Leaves::Voxels;
			o.wood = mesh::Wood::Thin;
			o.leaf_grain = grain;
			const mesh::Mesh m = mesh::build(g.graph, o);
			size_t by[(int)Part::Count] = {};
			for (const mesh::Quad &q : m.quads)
				by[(int)q.part] += 4;
			std::cout << "  /" << grain << ": " << m.quads.size() * 4 << " (twigs " << by[(int)Part::Branch] + by[(int)Part::Wood]
					  << ", leaves " << by[(int)Part::Leaf] + by[(int)Part::Vein] << ", other " << by[(int)Part::Flesh] + by[(int)Part::Flower] << ")";
			total += m.quads.size();
		}
		std::cout << std::endl;
	}
	UASSERT(total > 0);
}

void BenchFloraMesh::benchVoxels()
{
	u64 print = 1469598103934665603ull;
	size_t quads = 0;
	for (const int32_t grain : { 16, 8, 4, 2, 1 }) {
		double total = 0, worst = 0;
		for (const Lineage &l : lineages(WORLD, (int)presets().size())) {
			const Traits t = traits(l, jungle());
			if (!t.lives || t.cover.on)
				continue;
			const Grown g = grown(t, l.seed);
			for (const mesh::Wood wood : { mesh::Wood::Thin, mesh::Wood::All }) {
				mesh::Opts o;
				o.leaves = mesh::Leaves::Voxels;
				o.wood = wood;
				o.leaf_grain = grain;
				const auto start = std::chrono::steady_clock::now();
				const mesh::Mesh m = mesh::build(g.graph, o);
				const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
				total += ms;
				worst = std::max(worst, ms);
				quads += m.quads.size();
				for (const mesh::Quad &q : m.quads) {
					print = fnv(print, q.corner.data(), sizeof(q.corner));
					print = fnv(print, q.normal.data(), sizeof(q.normal));
					print = fnv(print, &q.part, sizeof(q.part));
					print = fnv(print, &q.bone, sizeof(q.bone));
				}
			}
		}
		std::cout << "BenchFloraMesh: grain " << grain << ", " << total << " ms in all, the worst " << worst << " ms" << std::endl;
	}
	std::cout << "BenchFloraMesh: " << quads << " quads, fingerprint " << std::hex << print << std::dec << std::endl;
	UASSERT(quads > 0);
}
