// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/terra/planet/src/atlas.h"
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace planet {

/*
	Which of a planet's tiles are in the map's window (planning/sprint-39-tiles.md):
	the server's, the one place the window changes. A tile is put in when
	it's needed (round a player, or asked for), into an empty slot; when
	none is empty, the tile needed longest ago leaves first, so long as it
	isn't needed now. A tile leaves only once its blocks are out of the map
	(saved where they are on the planet). Every slot held by a tile needed
	now: the window is full, and that throws.
*/
class Pager
{
public:
	struct Hooks
	{
		// Take a slot's blocks out of the map, saving them; false when some
		// are in use (the slot isn't emptied, and another is tried).
		std::function<bool(int slot)> empty;
		// A slot holds another tile (or none) now: what's been sent of it is gone.
		std::function<void(int slot)> moved;
	};
	static constexpr double AROUND = 1024; // blocks round a player kept in the window
	// Ahead of a moving player, the tiles round its way for LEAD seconds on, every AROUND
	// blocks of it: a flight at speed otherwise reaches a tile's edge before the next is in,
	// and is held there (the mover waits for the window). An orbit goes 8000 blocks a
	// second. Faster than FASTEST is a jump (/travel, a respawn), not a lead.
	static constexpr double LEAD = 4;
	static constexpr double FASTEST = 50000; // blocks a second

	Pager(Atlas &atlas, Hooks hooks);

	// A new world: when every tile of every body fits the window, every
	// tile is put in, needed for ever (a small world is never paged). False
	// when it doesn't fit (the window starts empty).
	bool all();
	// A player's point on a body (from its centre, blocks), named so its
	// last is known: how it's moving is where it was then. None in the seam
	// (a mover held past its tile's edge till the next tile comes): kept
	// where it last was, led on as it was going.
	struct Where
	{
		int body;
		terragen::Atlas::Vec at;
	};
	struct Point
	{
		std::string who;
		std::optional<Where> where;
	};
	// The tiles round each of these points (at the ground under them), and
	// round where each is going (LEAD), at `now` (seconds). Whoever isn't
	// among them is forgotten.
	void keep(const std::vector<Point> &points, double now);
	// A tile in the window, at `now`: its slot.
	int need(const Atlas::TileId &tile, double now);
	// A cell's node, the tiles round it put in the window (AROUND: what's
	// made there steps across its tile's edges).
	Atlas::Node node(const Atlas::Cell &cell, double now);

private:
	// The tiles round a point, and round where it'll be (LEAD) at velocity v.
	void lead(int body, const terragen::Atlas::Vec &at, const terragen::Atlas::Vec &v, double now);

	Atlas &m_atlas;
	Hooks m_hooks;
	std::vector<double> m_needed; // by slot: when its tile was last needed
	struct Last
	{
		int body;
		terragen::Atlas::Vec at;
		double when;
		terragen::Atlas::Vec velocity; // blocks a second, as it was last seen going
	};
	std::unordered_map<std::string, Last> m_last; // each point's last, by who
};

} // namespace planet
