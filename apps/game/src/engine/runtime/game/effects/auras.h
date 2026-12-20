// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>

namespace engine { struct World; }

namespace effects_played {

class Played;

/*
	Auras (sprint 184): an item's effect (ItemDef.aura) worn at its holder's hand while it's held, played held by
	them (Played), so it goes where they go; put away, or they're gone, it stops and what it threw lives on.

	The server thread.
*/
class Auras
{
public:
	struct Opts
	{
		engine::World &world;
		Played &played;
		std::map<std::string, std::string> auras; // an effect by item
	};
	// Throws BaseException for an aura naming an effect no mod declared.
	static std::unique_ptr<Auras> boot(Opts o);

	// Each player's hand looked at: an aura put on or taken off.
	void step();

private:
	explicit Auras(Opts o) : o(std::move(o)) {}

	struct Worn
	{
		std::string item;
		uint32_t effect = 0;
	};
	Opts o;
	std::map<std::string, Worn> m_worn; // by player
};

} // namespace effects_played
