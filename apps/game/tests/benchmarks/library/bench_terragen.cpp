// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/benchmarks/perf.h"

#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include <cmath>
#include <filesystem>
#include <vector>

using namespace terragen;

/*
	What terragen costs the generator, on the default world: a column (World::ground, what each block column of
	a map block is made from), over a patch of neighbours as a spawn is made, and over places spread across the
	planet (every column a different cell, cold in the caches); and the planet itself made, with nothing
	kept. A result is per column, or per planet.
*/

namespace {

const char *const CODE = "TF28.dGVycmE"; // the default world

// A place a latitude and longitude (radians) stand at
Place at(double la, double lo)
{
	return Place((int32_t)std::llround(std::cos(la) * std::cos(lo) * PLACE_ONE), (int32_t)std::llround(std::sin(la) * PLACE_ONE),
			(int32_t)std::llround(std::cos(la) * std::sin(lo) * PLACE_ONE));
}

// A patch of `n` × `n` columns a block apart, at the map's middle
std::vector<Place> patch(const World &w, int n)
{
	const double R = w.radius() / 65536.0;
	std::vector<Place> out;
	for (int y = 0; y < n; y++)
		for (int x = 0; x < n; x++)
			out.push_back(at((y - n / 2) / R, (x - n / 2) / R));
	return out;
}

// `n` places spread over the sphere (a Fibonacci spiral): fixed, whatever the machine
std::vector<Place> spread(int n)
{
	std::vector<Place> out;
	const double golden = M_PI * (3 - std::sqrt(5.0));
	for (int i = 0; i < n; i++)
		out.push_back(at(std::asin(1 - 2 * (i + 0.5) / n), golden * i));
	return out;
}

std::shared_ptr<const World> world()
{
	std::filesystem::create_directories(".output/perf");
	keepGridsIn(".output/perf/grids", "bench", "bench"); // (its own folder: the planet is made once, then read)
	return worldFor(WorldCode::decode(CODE));
}

size_t make(const World &w, const std::vector<Place> &places)
{
	size_t solid = 0;
	for (const Place &p : places) {
		const Ground g = w.ground(p, w.sunlight(p, std::nullopt));
		solid += (size_t)(g.terrain > -1000000);
		perf::keep(g);
	}
	return solid;
}

} // namespace

BENCH("terragen: columns of the default world")
{
	const auto w = world();
	const auto near = patch(*w, 32);
	const auto far = spread(256);
	size_t solid = 0;
	perf::measure("terragen.column.patch", [&] { solid = make(*w, near); }, { .batch = near.size(), .unit = "column", .epochs = 5 });
	CHECK(solid == near.size());
	perf::measure("terragen.column.spread", [&] { solid = make(*w, far); }, { .batch = far.size(), .unit = "column", .epochs = 5 });
	CHECK(solid == far.size());
}

BENCH("terragen: the default planet made, nothing kept")
{
	keepGridsIn(".output/perf/grids-none", "none", "none");
	std::filesystem::remove_all(".output/perf/grids-none");
	WorldCode code = WorldCode::decode(CODE);
	size_t cells = 0;
	perf::measure("terragen.planet.default", [&] {
		std::filesystem::remove_all(".output/perf/grids-none");
		std::filesystem::create_directories(".output/perf/grids-none");
		const auto w = std::make_unique<World>(code);
		cells = (size_t)w->grid().size();
		perf::keep(cells);
	}, { .unit = "planet", .epochs = 3 });
	CHECK(cells > 0);
}
