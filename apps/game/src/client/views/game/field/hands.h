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
	looked at, outlined, its plant broken by a left click, or with a bigger
	size chosen (Tab) every plant in the half or whole block round it
	(2026-12-24); or, a seed held, the empty spot on the ground looked at,
	sown by a right click. The server decides (TOSERVER_SPOT); a break is
	shown at once, by the rule it breaks by (field/clearing.h).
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
	// spot (or cell, by size) swept over once (2026-12-22: as Minecraft's instant breaks), the one just broken not
	// again till it's let go; a sweep begun on plants takes the button till it's let go, so it never digs the ground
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
	// The outline of the cell `cells` across round a spot of the ground node, on the ground as it's drawn, from the
	// middle of the node `from` (the pointed thing's: the ground's for an area, the one over it for a plant)
	aabb3f outline(Map &map, v3s16 ground, int spot, int cells, v3s16 from) const;
	// A break shown at once: the plants the server will take out of the cell, gone from this client's plot
	void predict(const Spot &s);
	std::optional<Spot> m_aimed;
	std::optional<std::pair<v3s16, int>> m_broke; // the cell last broken while dig's held (its first spot)
};

} // namespace field
