// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/engine.h"
#include "library/platform/base/irr_v3d.h"
#include <string>



namespace arms {

/*
	What everyone near sees of arms (sprint 154), as particles: a gun's flash and the path of its shot,
	where a shot hits, a blast's flash, smoke and dust. Positions in nodes.
*/
class Effects
{
public:
	struct Opts
	{
		engine::World &world;
	};
	explicit Effects(Opts o) : o(o) {}

	// A shot leaving a muzzle at `at`, going `dir`.
	void muzzle(v3f at, v3f dir);
	// What the gun sounds like firing (`media`: a mod's sound, as its gun was declared), heard from `at`.
	void report(const std::string &media, v3f at);
	// Its path, from where it left to where it ended.
	void tracer(v3f from, v3f to);
	// It hitting something at `at`.
	void impact(v3f at);
	// A blast of `kg` of TNT at `at`.
	void blast(v3f at, double kg);

private:
	Opts o;
};

} // namespace arms
