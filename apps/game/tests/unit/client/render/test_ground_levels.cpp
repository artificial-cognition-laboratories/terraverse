// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/client/render/map/mesh/coarsen.h"
#include <random>

// The heights' levels (detail::eachLevel, made from each other) are exactly the mesher's (detail::coarsen, each from
// the finest), on tops of every kind of roughness
TEST_CASE("GroundMesh: the heights' levels are exactly the mesher's coarsening")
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
			CHECK(c.surface[i * g][j * g]);
			CHECK(h == c.cells[i * g][j * g]);
			seen++;
		});
		CHECK(seen > 0);
	}
}
