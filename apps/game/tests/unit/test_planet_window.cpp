// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/engine/build/keep/database/database-planet.h"
#include "src/engine/build/keep/database/database-sqlite3.h"
#include "src/engine/platform/system/filesys.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include <cmath>

/*
	A planet's window as the server keeps it (planning/sprint-39-tiles.md):
	the pager putting tiles in and taking them out, and the blocks of a tile
	kept where they are on the planet, whatever slot it's in.
*/

namespace {

using planet::Atlas;
const terragen::Atlas::Params EARTH = terragen::Atlas::standard(6371000);
constexpr int SLOTS = Atlas::SLOTS * Atlas::SLOTS;

// The n-th tile along segment 0's equator row, east.
Atlas::TileId nth(int n)
{
	return { Atlas::HOME, 0, n - 200, 0 };
}

struct Watched
{
	std::vector<int> emptied, moved;
	std::function<bool(int)> canEmpty = [](int) { return true; };
	planet::Pager::Hooks hooks()
	{
		return { [this](int s) { emptied.push_back(s); return canEmpty(s); }, [this](int s) { moved.push_back(s); } };
	}
};

} // namespace

TEST_CASE("PlanetWindow: the pager fills every slot, then takes out the longest unneeded")
{
	Atlas a(EARTH);
	Watched w;
	planet::Pager pager(a, w.hooks());
	// every slot filled, none emptied
	for (int n = 0; n < SLOTS; n++)
		CHECK(pager.need(nth(n), n * 0.01) == n);
	CHECK(w.emptied.empty());
	CHECK(w.moved.size() == (size_t)SLOTS);
	// needing a tile again keeps it
	CHECK(pager.need(nth(0), 10) == 0);
	// the one needed longest ago goes (tile 1, slot 1: 0 was needed again)
	const double later = 10;
	CHECK(pager.need(nth(SLOTS), later + 1) == 1);
	CHECK(w.emptied.back() == 1);
	CHECK(!a.slotOf(nth(1)));
	CHECK(*a.slotOf(nth(SLOTS)) == 1);
}

TEST_CASE("PlanetWindow: the pager skips a slot whose blocks are in use")
{
	Atlas a(EARTH);
	Watched w;
	w.canEmpty = [](int s) { return s != 0; };
	planet::Pager pager(a, w.hooks());
	for (int n = 0; n < SLOTS; n++)
		pager.need(nth(n), 0);
	// slot 0 is the oldest but its blocks are in use: slot 1 goes
	CHECK(pager.need(nth(SLOTS), 100) == 1);
	CHECK(*a.slotOf(nth(0)) == 0);
}

TEST_CASE("PlanetWindow: a pager with every tile needed refuses another")
{
	Atlas a(EARTH);
	Watched w;
	planet::Pager pager(a, w.hooks());
	for (int n = 0; n < SLOTS; n++)
		pager.need(nth(n), 1);
	// every tile needed now
	CHECK_THROWS_AS(pager.need(nth(SLOTS), 1), std::runtime_error);
	// and none taken out
	CHECK(w.emptied.empty());
}

TEST_CASE("PlanetWindow: the pager keeps the tiles round players")
{
	Atlas a(EARTH);
	Watched w;
	planet::Pager pager(a, w.hooks());
	const double lon = 97.5 * M_PI / 180, r = EARTH.radius;
	const terragen::Atlas::Vec here{ r * std::cos(lon), 0, r * std::sin(lon) };
	pager.keep({ { "p", planet::Pager::Where{ Atlas::HOME, here } } }, 0);
	const Atlas::Cell c(Atlas::HOME, a.body(planet::Atlas::HOME).locate(here));
	CHECK(a.slotOf(a.tileOf(c)));
	// the player's ground has a node, and it's the cell
	CHECK(*a.cell(a.node(c)) == c);
	CHECK((a.tiles().size() >= 1 && a.tiles().size() <= 4));
}

// Flying east at 2000 blocks a second: the tiles where it'll be in 4 s are in already,
// and a jump (faster than any flight) isn't led.
TEST_CASE("PlanetWindow: the pager leads a flight")
{
	Atlas a(EARTH);
	Watched w;
	planet::Pager pager(a, w.hooks());
	const double r = EARTH.radius;
	const auto east = [&](double blocks) {
		const double lon = 97.5 * M_PI / 180 + blocks / r;
		return terragen::Atlas::Vec{ r * std::cos(lon), 0, r * std::sin(lon) };
	};
	const auto kept = [&](double blocks) {
		return a.slotOf(a.tileOf(Atlas::Cell(Atlas::HOME, a.body(Atlas::HOME).locate(east(blocks))))).has_value();
	};
	pager.keep({ { "flier", planet::Pager::Where{ Atlas::HOME, east(0) } } }, 0);
	CHECK(!kept(2000 + 2000 * 4));
	pager.keep({ { "flier", planet::Pager::Where{ Atlas::HOME, east(2000) } } }, 1);
	CHECK(kept(2000 + 2000 * 2));
	CHECK(kept(2000 + 2000 * 4));
	// an orbit's 8000 a second: led all along its way, not just at its ends
	pager.keep({ { "orbit", planet::Pager::Where{ Atlas::HOME, east(500000) } } }, 0);
	pager.keep({ { "orbit", planet::Pager::Where{ Atlas::HOME, east(508000) } } }, 1);
	for (double s = 0.5; s <= 4; s += 0.5)
		CHECK_MESSAGE(kept(508000 + 8000 * s), s, " s along an orbit's way: not kept");
	// a jump: kept where it lands, nothing led from it
	pager.keep({ { "flier", planet::Pager::Where{ Atlas::HOME, east(200000) } } }, 2);
	CHECK(kept(200000));
	CHECK(!kept(200000 + 198000 * 2));
}

// A player in the seam (a mover held past its tile's edge till the next comes) has no
// point: kept where they last were, led on as they were going. (Skipped, the tile they
// waited for never came: an orbit stopped dead, 2026-12-02.)
TEST_CASE("PlanetWindow: the pager keeps a player in the seam where they were")
{
	Atlas a(EARTH);
	Watched w;
	planet::Pager pager(a, w.hooks());
	const double r = EARTH.radius;
	const auto east = [&](double blocks) {
		const double lon = 97.5 * M_PI / 180 + blocks / r;
		return terragen::Atlas::Vec{ r * std::cos(lon), 0, r * std::sin(lon) };
	};
	const auto kept = [&](double blocks) {
		return a.slotOf(a.tileOf(Atlas::Cell(Atlas::HOME, a.body(Atlas::HOME).locate(east(blocks))))).has_value();
	};
	pager.keep({ { "flier", planet::Pager::Where{ Atlas::HOME, east(0) } } }, 0);
	pager.keep({ { "flier", planet::Pager::Where{ Atlas::HOME, east(2000) } } }, 1);
	// every tile let go of (as if the window had moved on), then the flier's in the seam
	const auto window = a.window();
	for (int s = 0; s < (int)window.size(); s++)
		if (window[s])
			a.put(s, std::nullopt);
	pager.keep({ { "flier", std::nullopt } }, 2);
	CHECK(kept(2000));
	CHECK(kept(2000 + 2000 * 4));
}

// A block saved while its tile is in one slot loads from another; seam
// between slots is never kept.
TEST_CASE("PlanetWindow: a tile's blocks follow it between slots")
{
	unit::Scratch scratch;
	const std::string dir = scratch.path() + DIR_DELIM + "planet_window";
	fs::CreateAllDirs(dir);
	Atlas a(EARTH);
	const Atlas::TileId t = nth(3);
	a.put(5, t);
	{
		MapDatabasePlanet db(std::make_unique<MapDatabaseSQLite3>(dir), a, [](int b) -> std::unique_ptr<MapDatabase> { throw std::logic_error("a one-body atlas opened body " + std::to_string(b)); });
		db.beginSave();
		// a block of slot 5: its corner, 3 blocks in
		const s16 bx = (Atlas::ORIGIN + 5 * Atlas::SLOT) / 16 + 3, bz = Atlas::ORIGIN / 16 + 7;
		CHECK(db.saveBlock(v3s16(bx, -2, bz), "tile three"));
		// the seam block after slot 5: not kept
		CHECK(db.saveBlock(v3s16((Atlas::ORIGIN + 5 * Atlas::SLOT + Atlas::TILE) / 16, -2, bz), "seam"));
		db.endSave();
	}
	// the tile moves to slot 220
	a.put(5, std::nullopt);
	a.put(220, t);
	MapDatabasePlanet db(std::make_unique<MapDatabaseSQLite3>(dir), a, [](int b) -> std::unique_ptr<MapDatabase> { throw std::logic_error("a one-body atlas opened body " + std::to_string(b)); });
	std::string got;
	const s16 bx = (Atlas::ORIGIN + (220 % Atlas::SLOTS) * Atlas::SLOT) / 16 + 3;
	const s16 bz = (Atlas::ORIGIN + (220 / Atlas::SLOTS) * Atlas::SLOT) / 16 + 7;
	db.loadBlock(v3s16(bx, -2, bz), &got);
	CHECK(got == "tile three");
	// slot 5 is empty now: nothing there
	db.loadBlock(v3s16((Atlas::ORIGIN + 5 * Atlas::SLOT) / 16 + 3, -2, Atlas::ORIGIN / 16 + 7), &got);
	CHECK(got.empty());
	// the seam wasn't kept anywhere: the only row is the tile's
	db.loadBlock(v3s16((Atlas::ORIGIN + 5 * Atlas::SLOT + Atlas::TILE) / 16, -2, Atlas::ORIGIN / 16 + 7), &got);
	CHECK(got.empty());
}
