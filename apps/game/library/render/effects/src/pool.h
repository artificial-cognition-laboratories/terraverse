// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/effects/src/owner.h"
#include <cstdint>
#include <functional>
#include <vector>

namespace effects {

// Whether the block at a node is solid, for voxels that collide (none: nothing is)
using Solid = std::function<bool(int x, int y, int z)>;

// A voxel as it's drawn this frame
struct Voxel
{
	v3f at;         // its middle, m
	float size;     // its edge, m
	v3f rgb;        // linear
	float emission; // 0 lit by the world only; 1 its colour's own light
};

// One voxel being thrown
struct Spawn
{
	v3f at, velocity;
	float life, size;
	float age;       // s it's already lived (thrown part way through a step)
	uint32_t owner;  // Playing's slot
	uint8_t emitter; // of its effect's
};

/*
	Every voxel alive, as flat arrays (a voxel is never an object): thrown into, stepped by its emitter's forces,
	bounced off the blocks, aged by its curves, and gathered for drawing by blend. A dead one's place is taken by
	the last. Holds at most `most`: past that a throw is refused and counted.
*/
class Pool
{
public:
	struct Opts
	{
		uint32_t most;
	};
	explicit Pool(Opts opts);

	// False when it's full (counted in dropped())
	bool add(const Spawn &s);
	// Each voxel moved on `dt` s; the dead let go (their owner's live counted down), the rest gathered to draw
	void step(float dt, std::vector<Owner> &owners, const Solid &solid);
	void clear(std::vector<Owner> &owners);

	const std::vector<Voxel> &glow() const { return m_glow; }
	const std::vector<Voxel> &solid() const { return m_solid; }
	uint32_t size() const { return (uint32_t)m_x.size(); }
	uint64_t dropped() const { return m_dropped; }

private:
	void remove(size_t i);
	// The block it moved into, if it's solid: pushed back out along the axes it crossed, its speed bounced
	void collide(size_t i, v3f from, const EmitterDef &e, const Solid &solid);

	Opts m_opts;
	std::vector<float> m_x, m_y, m_z, m_vx, m_vy, m_vz;
	std::vector<float> m_age, m_life, m_size;
	std::vector<uint32_t> m_owner;
	std::vector<uint8_t> m_emitter, m_rest;
	std::vector<Voxel> m_glow, m_solid;
	uint64_t m_dropped = 0;
	float m_clock = 0; // s: what turns the churn's field
};

} // namespace effects
