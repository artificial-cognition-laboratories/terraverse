// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <map>
#include <optional>
#include <string>
#include <vector>

class Map;
class PlayerSAO;
struct ItemStack;
namespace engine { struct World; }

/*
	Stations (sprints 200, 201): blocks that open something when they're used (ContentFeatures::station and
	::storage, a mod's `station` and `storage`).

	A crafting bench opens the player's whole crafting grid, the craft list's 3 × 3: the inventory shows only its
	top-left 2 × 2, so nothing goes in the rest unless a bench is open, and what's there is put back in their
	inventory when it's closed (or dropped at their feet, if it won't fit). A store (a chest) opens its own slots,
	its node's inventory list `store`, made as it's first opened; only those with it open may move its things, and
	broken, what's in it falls out. A kiln or a furnace is a store of three lists, fired (firing/firing.h).

	One open a player, kept here; the server tells the page (server/runtime/players). Server thread only.
*/
namespace stations {

class Stations
{
public:
	static constexpr s32 GRID = 3;          // the craft list's width: a bench uses all of it
	static constexpr f32 REACH = 6.f;       // nodes: further from theirs than this, it closes
	static constexpr u32 ACROSS = 9;        // a store's slots a row, as the inventory's

	enum class Kind : u8 { CRAFTING, STORAGE, KILN, FURNACE };
	struct Open {
		v3s16 at;
		Kind kind;
		u16 slots = 0; // a store's
		u16 shown = 0xffff; // an oven's: its glow as last told, burn and fired in percent (told())
	};
	// Whether it's an oven, its things in its node (firing/firing.h).
	static bool oven(Kind kind) { return kind == Kind::KILN || kind == Kind::FURNACE; }

	// `player` used the block at `at`: open, if it's a station they're near enough to. Whether it was one.
	[[nodiscard]] bool use(engine::World &world, PlayerSAO *player, v3s16 at);
	// What `player` has open, if anything.
	std::optional<Open> open(const std::string &player) const;
	// Closed: a bench's grid back in their inventory. Nothing if none was open.
	void close(engine::World &world, PlayerSAO *player);
	// Whether slot `index` of the craft grid takes things for `player` now (-1: wherever there's room): the
	// inventory's 2 × 2 always, the rest only at a bench.
	bool takes(const std::string &player, s32 index) const;
	// Whether `player` may move things in the node inventory at `at`: only the store they have open.
	bool reaches(const std::string &player, v3s16 at) const;
	// An oven's glow for `player`, in percent: whether it's changed since they were last told it.
	bool told(const std::string &player, u8 burn, u8 fired);
	// Who's walked away from theirs, whose station's gone, or who's gone: closed. The names of those closed who are
	// still here (to tell).
	std::vector<std::string> step(engine::World &world);

	// What the store at p holds, taken out of it: to fall where it was when it's broken.
	static std::vector<ItemStack> emptied(Map &map, v3s16 p);

private:
	std::map<std::string, Open> m_open;
};

} // namespace stations
