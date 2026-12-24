// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <string>
#include <vector>

class Map;
class IItemDefManager;

/*
	Firing (sprint 201): what a kiln or a furnace makes of what's put in it, burning its fuel. An oven's node holds three
	lists, `fire_in` (what's fired), `fuel` and `fire_out` (what it made), and in its metadata the fuel still burning, how
	far the thing in it has fired, and the game time it was last tended.

	An oven isn't stepped: it's caught up when it's looked at (opened, or watched while open), the time since worked
	through fuel by fuel and piece by piece, as an unwatched site runs Scheduled (AGENTS.md: handovers conserve time).
	Nothing changes in it unwatched but the fire, since only who has it open may move its things. Built once the mods
	have declared their firings, then only read. Server thread.
*/
namespace firing {

enum class Oven : u8 { KILN, FURNACE };

class Firing
{
public:
	struct Def {
		Oven oven = Oven::KILN;
		std::string from;   // a thing, or "group:x"
		std::string output; // "name count"
		f32 seconds = 0;
	};
	struct Fuel {
		std::string from; // a thing, or "group:x"
		f32 seconds = 0;
	};
	struct Opts {
		std::vector<Def> defs;
		std::vector<Fuel> fuels;
	};
	explicit Firing(Opts o);

	// How it's going, each 0–1: the fuel left of the piece burning, and how far the thing in it has fired.
	struct Glow {
		f32 burn = 0;
		f32 fired = 0;
		bool operator==(const Glow &) const = default;
	};
	// The oven at p caught up to game time `now`, seconds. Its lists made if it hasn't them yet.
	Glow tend(Map &map, IItemDefManager &idef, v3s16 p, Oven oven, u32 now) const;

	static constexpr const char *LISTS[3] = { "fire_in", "fuel", "fire_out" };

private:
	const Def *firingOf(const IItemDefManager &idef, Oven oven, const std::string &item) const;
	const Fuel *fuelOf(const IItemDefManager &idef, const std::string &item) const;

	Opts m_opts;
};

} // namespace firing
