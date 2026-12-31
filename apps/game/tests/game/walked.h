// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A body finding its own way over a test's world (sprint 209): the mover a player's client plays, on the physics' own
// ground, pressing the keys navigate says, from what it's seen or from all that's loaded. No client: what a client
// adds (the engine's swimming, the network) is headless's check. Threads: the test's.
#pragma once

#include "library/universe/entities/movement/movement.h"
#include "library/universe/entities/navigate/navigate.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/sim/machines/workshop/limits.h"
#include <unordered_map>

namespace game_test {

class Walked
{
public:
	enum class Knows { Seen, Loaded };
	struct Opts
	{
		engine::World &world;
		v3f foot;
		Knows knows = Knows::Seen;
		navigate::Able able = workshop::limits(9.81f);
	};
	explicit Walked(Opts o);

	struct Went
	{
		std::optional<navigate::Journey::Why> why; // none: it never ended, in the time it had
		bool wet = false;   // it went into deep water, and that's as far as this body goes: swimming's the client's
		float took = 0;     // s
		bool hung = false;  // it had hold of something, on the way
		float hardest = 0;  // nodes/s: the fastest it hit the ground
		float went = 0;     // nodes across, all the way it went
		float turned = 0;   // radians its way turned, all of it, while it was going
		int fell = 0;       // times it came down over a node and a half
		int replans = 0;
		double planning = 0, worst = 0; // ms, all its plans and the longest
	};
	// Goes there; `each` is called every step (to move the world about under it).
	// Space, pressed now: in the air beside an edge, it takes hold.
	bool stands() const { return m_physics->character(m_mover->id()).on_ground; }
	void grab() { m_mover->pressJump(); }
	Went go(const navigate::Goal &goal, float seconds, const std::function<void(float at)> &each = nullptr);

	v3f foot() const { return v3f::from(m_mover->now()); }
	void put(v3f foot);
	// Left alone till it's come to rest, sliding and falling as it does.
	void settle();
	// A block of the map's changed: its ground is read again.
	void changed(v3s16 node);
	navigate::Memory &memory() { return m_memory; }
	// All that's loaded, as it is now, planned over: whether there's a way at all.
	navigate::plan::Route known(const navigate::Goal &goal);
	// The cells about a node, a slice north to south through it: each what's solid in it and by its −z and +z sides.
	std::string drawn(v3s16 node);
	const navigate::Cell *cell(v3s16 p) { const navigate::Chunk *c = there(navigate::chunkOf(p)); return c ? &c->cells[navigate::indexIn(p)] : nullptr; }

private:
	const navigate::Chunk *there(v3s16 block);

	engine::World &m_w;
	Opts m_opts;
	std::unordered_map<v3s16, std::shared_ptr<const navigate::Chunk>> m_there; // null: not loaded
	std::unique_ptr<physics::World> m_physics;
	std::unique_ptr<movement::Mover> m_mover;
	navigate::Memory m_memory;
	navigate::Sight m_sight;
	float m_yaw = 0, m_pitch = 0;
};

} // namespace game_test
