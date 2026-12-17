// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/effects/src/owner.h"
#include "library/render/effects/src/pool.h"
#include <cstdint>
#include <vector>

namespace effects {

// An effect played, while it's playing: its slot and which play of the slot's
struct Id
{
	uint32_t slot = 0;
	uint32_t gen = 0; // 0: none
};

struct Play
{
	Def def;
	v3f at{ 0, 0, 0 };
	v3f dir{ 0, 1, 0 };
	uint64_t seed = 0;
	float length = 0; // a line's or bolt's, overriding its emitters' (lightning reaching what it strikes); 0: theirs
};

/*
	The effects being played: each one's place, how long it's played, and what it owes its emitters, thrown into
	the pool as each step comes. A slot is free again once its effect has stopped and nothing it threw is left.
*/
class Playing
{
public:
	Id play(const Play &p);
	// It's somewhere else now (a projectile's): its voxels from here on are thrown from between there and here
	void move(Id id, v3f at, v3f dir);
	// It throws no more; what it threw lives on
	void stop(Id id);
	// Each emitting effect's voxels for the next `dt` s thrown into the pool
	void emit(float dt, Pool &pool);
	// Slots let go whose effects are done
	void sweep();
	void clear();

	std::vector<Owner> &owners() { return m_owners; }
	const std::vector<Owner> &owners() const { return m_owners; }
	// Effects still emitting
	uint32_t emitting() const;

private:
	Owner *find(Id id);
	void emitOne(uint32_t slot, float dt, Pool &pool);

	std::vector<Owner> m_owners;
};

} // namespace effects
