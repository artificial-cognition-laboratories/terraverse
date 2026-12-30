// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/people.h"
#include "library/platform/base/irr_v3d.h"
#include <chrono>
#include <map>
#include <optional>
#include <random>
#include <string>

class PlayerSAO;
class RemotePlayer;
namespace engine { struct World; }
struct ItemStack;

namespace arms {

class Shots;
class Bullets;
class Effects;
struct Gun;
struct Table;

/*
	Guns in players' hands (sprint 154): a shot asked for (the dig button, the client's aim) fired if the gun
	held is loaded and it's been long enough since the last; a reload asked for takes the gun's time, then
	fills it from the rounds they carry, or puts one in at a time till it's full or they fire. A bow's drawn as the button
	goes down and loosed as it's let go, as hard as it was drawn (sprint 208). Everyone's told what it's doing (told.h).
	 What's loaded is the gun's own (its item's metadata), so it keeps it
	in a chest. What they hold is told to their HUD ("arms.held") as it changes.
*/
class Guns
{
public:
	struct Opts
	{
		engine::World &world;
		const Table &table;
		Shots &shots;
		Bullets &bullets;
		Effects &effects;
	};
	explicit Guns(Opts o) : o(o) {}

	// A shot along `dir`, if the gun they hold may fire: from `from` (nodes: the muzzle as their client draws it,
	// arms/muzzle.h), else from ahead of their eyes.
	void fire(PlayerSAO &who, v3f dir, std::optional<v3f> from);
	// The gun they hold loaded, its reload time from now.
	void reload(PlayerSAO &who);
	// The bow they hold drawn, from now.
	void draw(PlayerSAO &who);
	// Every gun there is, to a player as they join ("arms").
	void tell(RemotePlayer *player) const;
	// Reloads finished, and what each holds told to them if it's changed.
	void step();

private:
	using Clock = std::chrono::steady_clock;
	struct Reloading
	{
		Clock::time_point done;
		u16 slot; // the hotbar slot of the gun being loaded: changing it stops loading
	};
	// The gun they hold, and its stack; none if it isn't one.
	std::optional<std::pair<const Gun *, ItemStack>> held(PlayerSAO &who) const;
	// Rounds of `round` they carry.
	u32 carried(PlayerSAO &who, const std::string &round) const;
	// Up to `most` rounds into their gun, from what they carry (none taken in creative). Whether any were.
	bool load(PlayerSAO &who, u16 most);
	// Rounds it can fire now: what's in it, or for a bow what they carry.
	u16 ready(PlayerSAO &who, const Gun &gun, const ItemStack &stack) const;
	// How hard their bow's drawn, 0..1, let go now.
	float loosed(const std::string &name, const Gun &gun);
	// What they hold, for their HUD.
	std::string shown(PlayerSAO &who) const;

	// how far a player's shots have bloomed their gun (bloom.h), as of their last shot
	struct Heat
	{
		float degrees = 0;
		Clock::time_point at;
	};

	Opts o;
	std::map<std::string, Heat> m_heat;
	std::map<std::string, Clock::time_point> m_fired;     // each player's last shot
	std::map<std::string, Reloading> m_reloading;
	std::map<std::string, Clock::time_point> m_drawing;   // since when each has drawn
	std::map<std::string, std::string> m_shown;           // what each was last told
	std::mt19937 m_random{ std::random_device{}() };      // where each shot strays
};

} // namespace arms
