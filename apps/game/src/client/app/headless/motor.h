// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/navigate/navigate.h"
#include "src/client/app/headless/hands/hands.h"
#include "src/client/app/headless/hands/things.h"
#include "src/engine/runtime/state/objects/player.h"
#include <json/json.h>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace headless {

/*
	What a body can be told to do, and the doing of it (axon.body/1's controls): `/legs` and
	`/hands`, switches; `/look`, the view's yaw and pitch as velocities in rad/s; `/hold`, which slot's in the hand;
	`/items`, a thing moved from a slot to a slot, once each command. A skill presses these and nothing else (Driven).

	A command holds for HOLD ms and is then let go (the control's lapse): a mind that goes quiet
	leaves a body that stops, never one walking off a cliff on its last command. What's out of
	range is clamped, and `applied` says what took effect. It reaches the player as a
	PlayerControl, as a person's keys and mouse do (Game::updatePlayerControl).
*/
// What a skill, or a reflex, presses in place of the mind's own: only what it needs.
struct Driven
{
	std::optional<navigate::Keys> keys;   // legs and view
	std::optional<Hands::Pressed> hands;
};

class Motor
{
public:
	explicit Motor(int hotbar = 9) : m_hotbar(hotbar) {}
	// How long a command holds before it lapses, ms.
	static constexpr unsigned HOLD = 250;
	// The fastest a view turns, rad/s.
	static constexpr float TURN = 6.2832f;

	// What took effect of one command, after clamping: the body contract's `applied`.
	struct Applied
	{
		std::string channel;
		unsigned long long seq;
		std::vector<float> values;
	};
	// One step's doing: what the player's told, and the commands that took effect in it.
	// Whether the mind has the legs just now.
	bool walks() const { return m_held.count("/legs"); }
	struct Step
	{
		PlayerControl control;
		std::vector<Applied> applied;
		Hands::Pressed hands;
		// what's put in the hand, and what's moved; and the command each was, for a refusal to name
		std::optional<int> slot;
		std::optional<Things::Move> move;
		unsigned long long slot_seq = 0, move_seq = 0;
		bool jumps = false, crouches = false; // Space and Ctrl going down: what grabs, pulls up and lets go
		std::optional<v3s16> used; // and on this block, by a skill
	};

	// The controls as the manifest declares them; `muscles`: whether the mind has the body's own, or only its voice.
	static Json::Value declared(bool muscles);

	// A command on one channel, at `now` (ms, the body's clock). Why not, when it's refused.
	std::optional<std::string> accept(const std::string &channel, unsigned long long seq,
			const std::vector<float> &values, unsigned long long now);
	// What the player does for `dtime` (s), at `now`: held commands applied, lapsed ones let go. A skill with the legs
	// presses `driven` instead of what /legs and /look hold, its view turned no faster than a mind's.
	Step step(float dtime, unsigned long long now, const Driven &driven);
	// The view, in degrees as the engine keeps it: yaw + left, pitch + down.
	float yaw() const { return m_yaw; }
	float pitch() const { return m_pitch; }
	// Turned by the world, not the mind: a teleport, crossing a planet's seam.
	void face(float yaw, float pitch);
	void turn(float yaw) { m_yaw += yaw; }

private:
	int m_hotbar;
	bool m_jumping = false, m_crouching = false;
	struct Held
	{
		std::vector<float> values;
		unsigned long long seq;
		unsigned long long until;
		bool answered;
	};
	std::map<std::string, Held> m_held;
	float m_yaw = 0, m_pitch = 0;
};

} // namespace headless
