// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_aabb3d.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include <line3d.h>
#include <optional>
#include <string>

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
	std::optional<Aimed> aim(const core::line3d<f32> &shootline, const PointedThing &found, const std::string &held);
	// The buttons pressed this frame: whether the spot aimed at took them
	bool press(bool dig, bool place);

private:
	enum class Verb : u8 { Break = 0, Sow = 1 }; // (field::Field::Verb, the server's)
	struct Spot
	{
		v3s16 ground;
		int spot;
		Verb verb;
	};
	Opts o;
	std::optional<Spot> m_aimed;
};

} // namespace field
