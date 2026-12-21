// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/benchmarks/perf.h"

#include "library/universe/worlds/gen/terra/planet/planet.h"
#include <algorithm>
#include <cmath>
#include <vector>

using planet::Atlas;

/*
	What the atlas costs where the client and server ask it for every block and every move: the cell a node
	stores (collision, meshing, the map's reads), a step across a seam to the neighbouring grid, and a mover
	carried into another grid. The default world's size (8192 round), every tile in the window. A result is
	per node asked.
*/

namespace {

constexpr double SIZE = 8192; // blocks round: the game's default world

const Atlas &atlas()
{
	static const Atlas a = Atlas::resident(terragen::Atlas::standard(SIZE / (2 * M_PI)));
	return a;
}

// Nodes spread over every tile: inside it, and along its edges where seams are (a fixed walk, no random)
struct Nodes
{
	std::vector<Atlas::Node> inside, edge;
};

Nodes nodes(const Atlas &a)
{
	Nodes out;
	for (const Atlas::Tile &t : a.tiles()) {
		const int32_t y = std::max(t.k0, std::min(0, t.k1));
		for (int32_t z = t.rect.z; z < t.rect.z + t.rect.depth; z += 7)
			for (int32_t x = t.rect.x; x < t.rect.x + t.rect.width; x += 29) {
				const bool edge = x - t.rect.x < 29 || z - t.rect.z < 7 || x + 29 >= t.rect.x + t.rect.width || z + 7 >= t.rect.z + t.rect.depth;
				(edge ? out.edge : out.inside).push_back({ x, y, z });
			}
	}
	return out;
}

} // namespace

BENCH("planet: the atlas's lookups")
{
	const Atlas &a = atlas();
	const Nodes n = nodes(a);
	REQUIRE(!n.inside.empty());
	REQUIRE(!n.edge.empty());
	// every 64th, a few thousand a run
	const auto thin = [](const std::vector<Atlas::Node> &all, size_t keep) {
		std::vector<Atlas::Node> out;
		for (size_t i = 0; i < keep && !all.empty(); i++)
			out.push_back(all[i * all.size() / keep]);
		return out;
	};
	const auto inside = thin(n.inside, 2048), edge = thin(n.edge, 1024);

	size_t cells = 0;
	perf::measure("planet.cell.inside", [&] {
		cells = 0;
		for (const Atlas::Node &p : inside)
			cells += a.cell(p).has_value();
	}, { .batch = inside.size(), .unit = "node" });
	CHECK(cells > inside.size() / 2);

	size_t stepped = 0;
	perf::measure("planet.step.edge", [&] {
		stepped = 0;
		for (const Atlas::Node &p : edge)
			for (const int axis : { 0, 2 })
				for (const int sign : { -1, 1 })
					stepped += a.step(p, axis, sign).has_value();
	}, { .batch = edge.size() * 4, .unit = "step" });
	CHECK(stepped > 0);

	// a mover a step and a half off a node, as a body that crosses a seam is
	size_t carried = 0;
	perf::measure("planet.carry.edge", [&] {
		carried = 0;
		for (const Atlas::Node &p : edge)
			carried += a.carry(p.x, p.y, p.z, p.x + 1.5, p.y, p.z - 1.5).has_value() + a.carry(p.x, p.y, p.z, p.x - 1.5, p.y, p.z + 1.5).has_value();
	}, { .batch = edge.size() * 2, .unit = "move" });
	CHECK(carried > 0);

	size_t inside_carried = 0;
	perf::measure("planet.carry.inside", [&] {
		inside_carried = 0;
		for (const Atlas::Node &p : inside)
			inside_carried += a.carry(p.x, p.y, p.z, p.x + 0.5, p.y, p.z + 0.5).has_value();
	}, { .batch = inside.size(), .unit = "move" });
	CHECK(inside_carried < inside.size());
}
