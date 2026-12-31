// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/arms/firing.h"
#include "src/client/world/magic/casting.h"
#include "src/client/world/player/gathering.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include <optional>

class Client;
class LocalPlayer;
class UiValues;
struct ItemStack;

namespace headless {

/*
	A body's hands (sprint 210): what a player's mouse buttons and F do, at whatever the body looks at, by the same calls
	and at the same pace as Game's (processPlayerInteraction): a block's dug for as long as it takes, a creature's punched
	once an interval, a gun fires. The switches are `/hands`', or a skill's that presses them instead.

	TEMP(2026-12-31): not yet by a body: the quarter grid's plants (field::Hands), fruit picked, machines grabbed.
*/
class Hands
{
public:
	struct Opts
	{
		Client &client;
		const UiValues &told;
	};
	explicit Hands(Opts o);

	// What's held down.
	struct Pressed
	{
		bool dig = false, place = false, use = false, reload = false;
	};
	// A step of `dt` (s), looking `yaw` and `pitch` (degrees, the engine's).
	void step(float dt, float yaw, float pitch, const Pressed &pressed);

	// What it looks at within its reach, as of the last step.
	const PointedThing &at() const { return m_at; }
	// What it would look at within its reach, turned toward a place (nodes).
	PointedThing toward(const v3f &place) const;
	// How far through the block it's digging, 0–1; none while it isn't.
	std::optional<float> digging() const;
	// How far it reaches with what it holds, nodes.
	float reach() const;

private:
	PointedThing look(const ItemStack &tool, const ItemStack &hand, const v3f &ahead) const;
	void dig(float dt, const ItemStack &selected, const ItemStack &hand);
	void letGo(); // the block it was digging
	void punch(bool pressed, const ItemStack &tool, const ItemStack &hand);
	void place(const ItemStack &selected);
	void use();

	Client &m_client;
	arms::Firing m_firing;
	magic::Casting m_casting;
	Gathering m_gathering;
	Pressed m_was;
	PointedThing m_at;
	std::optional<PointedThing> m_digging; // the block, from when it was started on
	float m_dug = 0, m_takes = 0;          // s: how long it has been, and how long it takes
	float m_rests = 0;                     // s till it may start another
	float m_placed = 0;                    // s since it last placed, the button held
};

} // namespace headless
