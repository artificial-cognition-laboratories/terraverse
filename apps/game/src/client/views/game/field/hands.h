// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_aabb3d.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include <line3d.h>
#include <optional>
#include <string>

class Map;

class Client;

namespace field {

/*
	The quarter grid's plants in the player's hands (sprint 171): the spot
	looked at, outlined, its plant broken by a left click; or, a seed held,
	the empty spot on the ground looked at, sown by a right click. The
	server decides (TOSERVER_SPOT); nothing's predicted.
*/
class Hands
{
public:
	struct Opts
	{
		Client *client;
	};
	explicit Hands(Opts opts) : o(opts) {}

	// What's looked at along the shootline, in front of what the map's ray found; `held`: the wielded item's name
	struct Aimed
	{
		PointedThing pointed; // the spot's stand (a node), as the outline's drawn round
		aabb3f box;           // its outline, BS, from the stand node's middle
	};
	// `cells`: the size chosen (Tab: 4, 2 or 1 spots across), what a hoe tills and a seed's sown over
	std::optional<Aimed> aim(const core::line3d<f32> &shootline, const PointedThing &found, const std::string &held, int cells);
	// The buttons this frame (dig: held; place: pressed): whether the spot aimed at took them. Dig held breaks each
	// spot swept over once (2026-12-22: as Minecraft's instant breaks), the one just broken not again till it's let go
	bool press(bool dig, bool place);
	// Dig let go, wherever it's aimed: a sweep's over
	void released() { m_broke.reset(); }

private:
	enum class Verb : u8 { Break = 0, Sow = 1, Till = 2 }; // (field::Field::Verb, the server's)
	struct Spot
	{
		v3s16 ground;
		int spot;
		Verb verb;
		int cells = 1;
	};
	Opts o;
	std::optional<Aimed> area(Map &map, const PointedThing &found, Verb verb, int cells);
	std::optional<Spot> m_aimed;
	std::optional<std::pair<v3s16, int>> m_broke; // the spot last broken while dig's held
};

} // namespace field
