// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/arms/src/kinds.h"
#include "src/engine/runtime/game/arms/shots.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace effects_played { class Played; }
namespace engine { struct World; }

namespace arms {

/*
	Shots as they're seen (sprint 191): a gun's tracer, the mod's effect, flown from the muzzle to where its shot
	struck, and the shot landed there as it arrives: what it hit harmed, its impact played. What it strikes was
	decided at once (Shots); it lands when it's seen to, flying slower than a real bullet (SEEN), slow enough
	for the eye to follow, so nothing falls before the shot reaches it.

	The server thread.
*/
class Bullets
{
public:
	struct Opts
	{
		engine::World &world;
		Shots &shots;
		effects_played::Played *played; // none: no mod declared any effects
	};
	explicit Bullets(Opts o) : o(o) {}
	static constexpr float FLASHES = 0.25f; // s a flash is held at the muzzle

	static constexpr float SEEN = 180; // m/s a tracer flies at

	// A shot from `from` (nodes) that struck `hit` (Shots::Landing::LATER), fired by object `by`: its tracer flown
	// there, then it's landed and its impact played, each effect when given.
	void fly(v3f from, const Shots::Hit &hit, const Shot &shot, u16 by, const std::optional<std::string> &tracer,
			const std::optional<std::string> &impact);
	// A gun's flash, held by who fired (`object`): the clients put it at the muzzle of the gun in their hands. Stopped
	// once it's had its moment, what it threw (its smoke) living on.
	void flash(const std::string &effect, uint16_t object);
	// Tracers arrived: stopped, their impacts played; flashes done, stopped.
	void step(float dtime);

private:
	struct Flying
	{
		uint32_t id;  // its tracer's (0: none)
		float left;   // s till it's there
		Shots::Hit hit;
		Shot shot;
		u16 by;
		std::optional<std::string> impact;
	};
	void land(const Flying &f);

	Opts o;
	std::vector<Flying> m_flying;
	struct Flashing
	{
		uint32_t id;
		float left;
	};
	std::vector<Flashing> m_flashing;
};

} // namespace arms
