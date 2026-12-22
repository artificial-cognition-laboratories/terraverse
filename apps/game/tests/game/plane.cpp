// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Disc and cube worlds (sprint 188: .agents/planning/sprint-188-world-shapes.md), made from their codes: inside the
// edge, bedrock at the bottom with nothing under it and ground over it, and nothing past where the land ends;
// outside, nothing at all. A disc of the planet's land, a cube of noise.
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/build/make/mapgen_plane.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"

using game_test::TestWorld;
namespace worlds = game_test::worlds;

TEST_CASE("a disc's or a cube's world is its land inside its edge, and nothing past it")
{
	for (const char *code : { "TF30.ZmxhdA.AAKAqoCAAGZAgICAgICAgICCVQEAALDkjDk",
				 "TF30.ZmxhdA.AAKAqoCAAGZAgICAgICAgICCVQIAAYAAgAA" }) {
		CAPTURE(code);
		TestWorld world = TestWorld::boot({ .world = worlds::Planet{ .code = code } });
		const MapgenParams *params = world.world().emerge->mgparams;
		REQUIRE(params->mgtype == MAPGEN_PLANE);
		const terragen::Plane plane = *terragen::WorldCode::decode(code).plane;
		const s16 bottom = (s16)(params->water_level - plane.depth());
		const s16 top = (s16)(params->water_level + 320), reach = (s16)(plane.across / 2 + 16);
		world.load({ (s16)-reach, (s16)(bottom - 2), (s16)-reach }, { reach, top, reach });

		int inside = 0, dry = 0;
		for (s16 z = -reach; z <= reach; z += 3)
			for (s16 x = -reach; x <= reach; x += 3) {
				CAPTURE(x);
				CAPTURE(z);
				s16 ground = bottom - 3; // the highest block that isn't air
				for (s16 y = bottom - 2; y <= top; y++)
					if (world.node({ x, y, z }) != "air")
						ground = y;
				if (!plane.holds(x, z)) {
					CHECK(ground < bottom - 2); // past the edge: nothing
					continue;
				}
				inside++;
				CHECK(world.node({ x, bottom, z }) == "core:bedrock");
				CHECK(world.node({ x, (s16)(bottom - 1), z }) == "air");
				CHECK(ground > bottom);
				CHECK(ground < top);
				if (world.node({ x, ground, z }).find("water") == std::string::npos)
					dry++;
			}
		CHECK(inside > 0);
		CHECK(dry > 0); // land to stand on
	}
}
