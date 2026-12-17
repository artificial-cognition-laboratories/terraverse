// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/effects/src/bake.h"
#include <cstdint>
#include <vector>

namespace effects {

// A small, fast, seeded stream of numbers (splitmix64): the same seed throws the same voxels
struct Rng
{
	uint64_t state = 0;

	uint64_t next()
	{
		uint64_t z = (state += 0x9e3779b97f4a7c15ull);
		z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
		z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
		return z ^ (z >> 31);
	}
	// 0 to 1
	float unit() { return (float)(next() >> 40) / (float)(1ull << 24); }
	float between(float least, float most) { return least + (most - least) * unit(); }
};

// An effect being played: where it is, what it's thrown that's still alive. A slot of Playing's, read by the
// pool as it steps the voxels it threw.
struct Owner
{
	Def def;
	v3f at{ 0, 0, 0 };
	v3f dir{ 0, 1, 0 };   // a unit
	v3f motion{ 0, 0, 0 }; // m/s, from its moves
	v3f moved_to{ 0, 0, 0 };
	bool moved = false;   // a move since the last step
	float age = 0;        // s into this time round
	uint32_t live = 0;    // voxels of its still in the pool
	uint32_t gen = 0;     // which play this slot holds (an Id names one)
	bool used = false;
	bool emitting = false;
	Rng rng;
	std::vector<float> owed;  // each emitter's share of a voxel not yet thrown
	std::vector<bool> burst;  // each emitter's burst thrown, this time round
	float length = 0;         // the play's length for a line or bolt; 0: each emitter's own
	float stopped = 0;        // s since it stopped emitting (its light fading)
	// A bolt's path, made again as it flickers: segments from the effect's place, end to end, a fork's beside
	struct Segment
	{
		v3f a, b;
	};
	std::vector<Segment> path;
	float path_len = 0;  // m, all of them
	float path_age = 1e9f; // s since it was made
};

} // namespace effects
