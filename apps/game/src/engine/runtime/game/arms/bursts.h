// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/arms/src/kinds.h"
#include <random>

namespace effects_played { class Played; }
namespace engine { struct World; }

namespace arms {

class Blasts;
class Effects;
class Shots;

/*
	What goes off (sprint 208): a grenade whose fuse is out, a rocket where it lands, a charge. Its casing flies
	apart as shots, its blast is released, what's round it is set alight, and it's seen and heard.
*/
class Bursts
{
public:
	struct Opts
	{
		engine::World &world;
		Blasts &blasts;
		Shots &shots;
		Effects &effects;
		effects_played::Played *played; // none: no mod declared any effects
	};
	explicit Bursts(Opts o) : o(o) {}

	// `burst` at `at` (nodes), facing `facing` (a cone's way), thrown or fired by object `by` (0: no one's), who it's owed to.
	void release(const Burst &burst, v3f at, u16 by, v3f facing = v3f(0, 1, 0));

private:
	Opts o;
	std::mt19937 m_random{ std::random_device{}() }; // which way each fragment flies
};

} // namespace arms
