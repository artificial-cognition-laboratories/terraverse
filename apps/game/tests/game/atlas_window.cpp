// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The atlas's window, its bodies, and digging into it (sprints 30, 39, 40; was tests/checks/window.sh, bodies.sh and
// atlas-dig.sh and their probes), on the engine's world alone: a mark made at the spawn survives its tile leaving
// the map and coming back; the home and its moon share the window, each its own sky, land and air, a mark on each
// found again by its place, the moon's kept in its own map; a shaft dug down from the equator a node at a time, no
// step after each dig late enough to be felt.
#include "tests/game/check.h"
#include "tests/game/atlas.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/state/terra.h"
#include "tests/unit/cpu_time.h"
#include <cmath>
#include <filesystem>

using game_test::TestWorld;
namespace atlas = game_test::atlas;
namespace worlds = game_test::worlds;

namespace {
// A planet far bigger than the map holds at once.
const char *const BIG = "atlas-v2 radius=250000 segments=24 capLatitude=85 core=62500 rounding=0.95 height=256";
constexpr float HOLD = 32; // s: past the pager's hold on a tile no one's asked for
} // namespace

TEST_CASE("a mark made at the spawn survives its tile leaving the map and coming back")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Planet{ .code = "TF30.dGVycmE", .atlas = BIG } });
	engine::World &w = world.world();
	const planet::Atlas &a = atlas::of(w);
	const v3s16 spawn = world.spawn();
	const planet::Atlas::Cell cell = *a.cell({ spawn.X, spawn.Y, spawn.Z });
	world.load(spawn - v3s16(16, 16, 16), spawn + v3s16(16, 16, 16));
	const auto [lat, lon] = *atlas::place(w, spawn);
	world.set(spawn + v3s16(0, 3, 0), "core:seam"); // a mark: a node the ground never has

	// past the pager's hold, the window filled with elsewhere: a quarter turn and more from the spawn, so never its tile
	world.run(HOLD);
	bool gone = false;
	for (int n = 0; n <= 400 && !gone; n++) {
		try {
			atlas::node(w, (-60 + (n % 23) * 5) * M_PI / 180, lon + (90 + (n / 23) * 10) * M_PI / 180, 0);
		} catch (const std::exception &) {
			// (the window full, as it should be)
		}
		const auto now = a.cell({ spawn.X, spawn.Y, spawn.Z });
		gone = !now || !(*now == cell);
	}
	REQUIRE(gone); // the spawn's tile left the map

	// and back: the same place on the planet, the same cell, the mark kept
	world.run(HOLD);
	const v3s16 again = *atlas::node(w, lat, lon, spawn.Y);
	const planet::Atlas::Cell found = *a.cell({ again.X, again.Y, again.Z });
	CHECK(found.i == cell.i);
	CHECK(found.j == cell.j);
	CHECK(found.k == cell.k);
	world.load(again - v3s16(16, 16, 16), again + v3s16(16, 16, 16));
	CHECK(world.node(again + v3s16(0, 3, 0)) == "core:seam");
}

TEST_CASE("the home and its moon share the window, each its own; a mark on each is found again by its place")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Planet{ .code = "TF30.dGVycmE", .atlas = BIG } });
	engine::World &w = world.world();
	const planet::Atlas &a = atlas::of(w);
	const int home = planet::Atlas::HOME, moon = atlas::body(w, "moon");
	const auto bodyAt = [&](v3s16 p) { return a.bodyAt({ p.X, p.Y, p.Z }); };
	const auto placeOf = [&](v3s16 p) { return a.cell({ p.X, p.Y, p.Z }); };
	const auto posOf = [&](const planet::Atlas::Cell &cell) {
		const planet::Atlas::Node n = w.pager->node(cell, w.uptime);
		return v3s16(n.x, n.y, n.z);
	};
	const auto walkable = [&](v3s16 p) { return w.defs.ndef()->get(world.node(p)).walkable; };
	const v3s16 spawn = world.spawn();
	CHECK(bodyAt(spawn) == home);
	world.load(spawn - v3s16(16, 16, 16), spawn + v3s16(16, 16, 16));

	// land on the moon: the first of a few places that isn't sea. A column's window from 40 layers under the
	// generator's ground to 120 over it, since a body without a sea has no reason to keep its land near layer 0
	std::optional<v3s16> on;
	for (const auto [lat, lon] : { std::pair{ 0.3, 1.0 }, { -0.4, 2.0 }, { 0.6, -1.5 }, { -0.2, -2.5 }, { 0.1, 0.2 }, { 0.8, 3.0 } }) {
		REQUIRE(bodyAt(*atlas::node(w, lat, lon, 0, moon)) == moon);
		const int floor = terraSurface(w, *atlas::node(w, lat, lon, 0, moon)).ground - 40;
		const v3s16 low = *atlas::node(w, lat, lon, floor, moon), high = *atlas::node(w, lat, lon, floor + 160, moon);
		world.load(v3s16(std::min(low.X, high.X), low.Y, std::min(low.Z, high.Z)) - v3s16(16, 16, 16),
				v3s16(std::max(low.X, high.X), high.Y, std::max(low.Z, high.Z)) + v3s16(16, 16, 16));
		for (int layer = floor; layer < floor + 160 && !on; layer++) {
			const v3s16 here = *atlas::node(w, lat, lon, layer, moon), above = *atlas::node(w, lat, lon, layer + 1, moon);
			if (world.node(above) == "air" && walkable(here))
				on = above;
		}
		if (on)
			break;
	}
	REQUIRE(on);
	// its sky, its land and its air, its own; and where /travel lands on it, on it
	CHECK(terraSun(w, intToFloat(*on, 1)).has_value());
	const std::optional<TerraWeather> air = terraWeather(w, intToFloat(*on, 1));
	REQUIRE(air);
	CHECK_FALSE(air->moving); // the moon's air isn't simulated
	const std::optional<v3s16> landing = terraLanding(w, moon, std::nullopt);
	REQUIRE(landing);
	CHECK(bodyAt(*landing) == moon);

	// a mark on each, kept as a place: while its tile is in, a place is its position
	struct Mark { planet::Atlas::Cell place; v3s16 pos; };
	std::vector<std::pair<int, Mark>> marks;
	for (const auto [body, pos] : { std::pair{ home, spawn + v3s16(0, 3, 0) }, std::pair{ moon, *on + v3s16(0, 2, 0) } }) {
		world.set(pos, "core:seam"); // a node the ground never has
		const auto place = placeOf(pos);
		REQUIRE(place);
		CHECK(place->body == body);
		CHECK(posOf(*place) == pos);
		marks.push_back({ body, Mark{ *place, pos } });
	}
	// every tile of both pushed out, past the pager's hold
	world.run(HOLD);
	for (int n = 0; n <= 400; n++) {
		try {
			atlas::node(w, (-60 + (n % 23) * 5) * M_PI / 180, (180 + (n / 23) * 10) * M_PI / 180, 0);
		} catch (const std::exception &) {
			// (the window full, as it should be)
		}
	}
	for (const auto &[body, m] : marks) {
		CAPTURE(body);
		const auto now = placeOf(m.pos);
		CHECK((!now || now->body != body || now->i != m.place.i || now->j != m.place.j)); // its tile left the map
	}
	// the moon's blocks kept in its own map
	const std::string kept = world.folder() + DIR_DELIM "bodies" DIR_DELIM "moon" DIR_DELIM "map.sqlite";
	REQUIRE(fs::PathExists(kept));
	CHECK(std::filesystem::file_size(kept) > 0);
	// and each mark found again by its place
	world.run(HOLD - 1);
	for (const auto &[body, m] : marks) {
		CAPTURE(body);
		const v3s16 pos = posOf(m.place);
		CHECK(bodyAt(pos) == body);
		world.load(pos - v3s16(16, 16, 16), pos + v3s16(16, 16, 16));
		CHECK(world.node(pos) == "core:seam");
	}
}

TEST_CASE("a shaft dug down from the equator: no step after a dig is late enough to be felt")
{
	constexpr double BUDGET = 50; // ms late: a dig the player doesn't feel
	TestWorld world = TestWorld::boot({ .world = worlds::Planet{ .code = "TF30.dGVycmE" } });
	engine::World &w = world.world();
	const double lon = 3 * M_PI / 180;
	const v3s16 top = *atlas::node(w, 0, lon, 4);
	world.load(top - v3s16(24, 48, 24), top + v3s16(24, 16, 24));
	const float tick = w.settings.active.step;
	int dug = 0;
	double worst = 0;
	for (s64 layer = 4; layer >= -36; layer--) {
		const std::optional<v3s16> p = atlas::node(w, 0, lon, layer);
		if (!p || !atlas::of(w).cell({ p->X, p->Y, p->Z }))
			continue;
		interact::dig(w, nullptr, *p);
		dug++;
		// the steps after, half a second of them: each one's work past its tick is how late it ran (it relights
		// round every change)
		for (float t = 0; t < 0.5f; t += tick) {
			const double t0 = threadCpuMs();
			world.step();
			worst = std::max(worst, threadCpuMs() - t0 - tick * 1000);
		}
	}
	CHECK(dug > 30);
	CAPTURE(worst);
	CHECK(worst < BUDGET);
}
