// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// effects' door: the only header included from outside the library (README.md).
#pragma once

#include "library/render/effects/src/bake.h"
#include "library/render/effects/src/def.h"
#include "library/render/effects/src/playing.h"
#include "library/render/effects/src/pool.h"
#include "library/render/effects/src/read.h"
#include <cstdint>

namespace effects {

/*
	Effects made of voxels (sprint 183): each played from its definition at a place, pointing a way, from a
	seed, and stepped each frame. What's drawn is gathered by blend (`glow`, `solid`); the client draws it. Pure:
	no engine, no GPU. The same defs, seeds and steps make the same voxels. Lengths are metres (a node).

	One thread: the client's main, which steps it and draws what it gathered.
*/
class Effects
{
public:
	struct Opts
	{
		uint32_t most = 65536; // voxels alive at once; a throw past it is dropped (Stats::dropped)
	};
	explicit Effects(Opts opts);

	Id play(const Play &p) { return m_playing.play(p); }
	void move(Id id, v3f at, v3f dir) { m_playing.move(id, at, dir); }
	void stop(Id id) { m_playing.stop(id); }
	// Everything gone at once
	void clear();
	// On by `dt` s; voxels that collide test `solid` (none: nothing is)
	void step(float dt, const Solid &solid = {});

	const std::vector<Voxel> &glow() const { return m_pool.glow(); }
	const std::vector<Voxel> &solid() const { return m_pool.solid(); }

	// A light an effect gives the world (its def's `light`), this step: at its place, its colour already scaled by
	// its brightness, reaching `radius` m
	struct Light
	{
		v3f at, rgb;
		float radius = 0;
	};
	// Every effect's lit now, brightest first
	const std::vector<Light> &lights() const { return m_lights; }

	struct Stats
	{
		uint32_t voxels = 0;  // alive
		uint32_t playing = 0; // still emitting
		uint64_t dropped = 0; // throws refused at the cap, since it was made
	};
	Stats stats() const;

private:
	void light();

	Playing m_playing;
	Pool m_pool;
	std::vector<Light> m_lights;
};

} // namespace effects
