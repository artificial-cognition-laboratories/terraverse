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
#include <vector>

class PlayerSAO;
namespace engine { struct World; }
struct ItemStack;

namespace effects_played { class Played; }
namespace matter { class Matter; }

namespace arms {

struct Spout;
struct Table;

/*
	Spouts in players' hands (sprint 189): a water gun, a lava thrower. While the dig button's held each pours
	drops of its substance from its tank, each flown through the air (pulled down, slowed by it) till it meets
	what's solid, and poured into the world's matter there: what a drop does where it lands is what that matter
	does (water douses fire and cools lava to rock; lava sets wood alight). Each drop plays its effect from the
	muzzle along the same arc, so clients see the stream without being told where each drop is. R fills the
	tank from that liquid within reach, or anywhere in creative. What's in the tank is the item's own (its
	metadata, litres); what they hold is told to their HUD ("arms.spout") as it changes.

	The server thread.
*/
class Spouts
{
public:
	struct Opts
	{
		engine::World &world;
		const Table &table;
		effects_played::Played *played; // none: drops fly unseen
	};
	explicit Spouts(Opts o) : o(o) {}

	// Whether what they hold is a spout.
	bool holds(PlayerSAO &who) const;
	// A drop along `dir`, if the spout they hold has some in it and it's been long enough since the last.
	void pour(PlayerSAO &who, v3f dir);
	// Its tank filled, if there's its liquid within reach (or they're in creative).
	void fill(PlayerSAO &who);
	// Drops flown on, those that have met something poured there, and what each holds told to them.
	void step(float dtime);

	// One drop of `item`'s, poured by no one from `from` (nodes) along `dir`, as a player's would be (a check's probe
	// asks). False if it isn't a spout.
	bool loose(const std::string &item, v3f from, v3f dir);
	// What a spout of `matter` pours, by substance and share of its mass: a substance alone, or a rock's minerals
	// (lava is basalt); none for neither.
	struct Part
	{
		size_t substance;
		double share;
	};
	static std::optional<std::vector<Part>> made(const matter::Matter &table, const std::string &matter);
	// Drops still in the air (a check's probe asks).
	size_t flying() const { return m_drops.size(); }

private:
	using Clock = std::chrono::steady_clock;
	struct Drop
	{
		v3f at, vel;        // m, m/s
		std::vector<std::pair<size_t, double>> moles; // of each substance in it
		double kelvin;
		float diameter, mass; // m, kg: what the air pushes on, and what it pushes
		float age = 0;      // s
	};
	// A drop of `spout`'s, from `from` along `dir`, flying, and its jet played.
	void launch(const Spout &spout, v3f from, v3f dir);
	// The spout they hold and its stack, if it's one.
	const Spout *held(PlayerSAO &who, ItemStack *stack) const;
	// Where a drop going from `a` to `b` lands, if it does: the place it's poured into, and the solid it struck (none
	// when it fell into a liquid).
	struct Landing
	{
		v3s16 at;
		std::optional<v3s16> on;
	};
	std::optional<Landing> meets(v3f a, v3f b) const;
	// What a drop does to the block it struck: hotter, it's a spark there; cooler, it takes the heat it warms by,
	// and boils off by, from it (water on a fire).
	void struck(v3s16 on, const Drop &d);
	std::string shown(PlayerSAO &who) const;

	Opts o;
	std::vector<Drop> m_drops;
	std::map<std::string, Clock::time_point> m_poured; // each player's last drop
	std::map<std::string, std::string> m_shown;        // what each was last told
	std::mt19937 m_random{ std::random_device{}() };
};

} // namespace arms
