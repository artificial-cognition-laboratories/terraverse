// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <optional>
#include <string>
#include <vector>

class Client;
class InventoryList;
class UiValues;
struct InventoryLocation;
struct ItemStack;

namespace headless {

/*
	What a body has, and moving it about (sprint 210): the inventory a person opens a page for. Its lists by name, and with a
	station open, that station's; from a slot of one to a slot of another, a craft's result taken, a thing let fall. What's
	asked for is the server's to allow, by the same rules as a page's (InventoryAction).
*/
class Things
{
public:
	struct Opts
	{
		Client &client;
		const UiValues &told;
	};
	explicit Things(Opts o) : m_client(o.client), m_told(o.told) {}

	// Every list there can be, in order: what `/items` names by index. MADE is what the grid makes of what's in it;
	// GROUND, only put to, is let fall.
	enum class List : u8 { MAIN, CRAFT, MADE, WORN, STORE, FIRE_IN, FUEL, FIRE_OUT, GROUND, COUNT };
	static const char *nameOf(List list);

	struct Move
	{
		List from, to;
		int from_slot = 0;
		int to_slot = -1; // -1: wherever there's room
		int count = 0;    // 0: all of it
	};
	// Asked of the server; or why it can't be asked.
	[[nodiscard]] std::optional<std::string> move(const Move &m);
	// What the grid holds made, `count` times, and taken.
	void craft(int count);
	// Held from now on; or why not.
	[[nodiscard]] std::optional<std::string> hold(int slot);
	// What's in a slot of MAIN put in the hand: chosen, or moved into the slot that is; or why not.
	[[nodiscard]] std::optional<std::string> wield(int slot);
	int held() const;
	int hotbar() const;

	// A list as it is; none: there's none such now (a chest's, with none open).
	const InventoryList *list(List list) const;
	// How many of something it carries, and the first slot of MAIN with it (-1: none).
	int count(const std::string &item) const;
	int slotOf(const std::string &item) const;

	// The station it has open, as the server says.
	struct Station
	{
		std::string kind; // crafting, storage, kiln, furnace
		v3s16 at;
		float burn = 0, fired = 0; // 0–1
	};
	std::optional<Station> station() const;
	void shut();

private:
	std::optional<InventoryLocation> where(List list) const;

	Client &m_client;
	const UiValues &m_told;
};

} // namespace headless
