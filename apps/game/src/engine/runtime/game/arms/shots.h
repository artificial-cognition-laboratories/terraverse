// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/arms/src/kinds.h"
#include <optional>

namespace engine { struct World; }
class ServerActiveObject;

namespace arms {

class Effects;

// The air at height `y` (nodes): its density (kg/m³), and the pull down (m/s²). Shots and a spout's drops fly in it.
struct Air
{
	float rho;
	v3f gravity;
};
Air airAt(engine::World &world, float y);

/*
	Shots in the world (sprint 154): each flown through the air (engine/runtime/game/arms/ballistics), step by step,
	till it hits a block, a player or a machine, or is spent. A player hit is harmed by the energy it still
	carries; a machine is pushed by its momentum. What's soft or open (a plant, water) it passes through.
	What's thin it goes through, slower (pierce.h). Bullets breaking the matter they hit is to come.
*/
class Shots
{
public:
	struct Opts
	{
		engine::World &world;
		Effects &effects;
	};
	explicit Shots(Opts o) : o(o) {}

	// What a shot ended on.
	enum class Ended { Spent, Block, Object };
	struct Hit
	{
		Ended ended;
		v3f at;        // nodes
		float speed;   // m/s it arrived at
		u16 object = 0; // the object hit
		v3f dir;        // the way it was going there
	};
	// How it's seen: a gun's shot leaves a trace and marks where it lands; a blast's fragments are its smoke.
	enum class Seen { Traced, Unseen };
	// Whether what it hit is harmed now, or when the caller lands it (land): a tracer seen flying (Bullets) lands it
	// as it arrives, so nothing's hurt before the shot's seen to reach it.
	enum class Landing { NOW, LATER };
	// Whether it goes on through what's thin (pierce.h), or ends on the first thing it strikes: a rocket, an arrow.
	enum class Stops { WHEN_SPENT, AT_FIRST };
	// One shot from `from` (nodes) along `dir`, fired by `by` (null: a blast), which it never hits.
	Hit fire(v3f from, v3f dir, const Shot &shot, ServerActiveObject *by, Seen seen, Landing landing = Landing::NOW, Stops stops = Stops::WHEN_SPENT);
	// What it does to what it hit.
	void land(const Hit &hit, const Shot &shot, ServerActiveObject *by);

private:
	// What it struck along the line from `a` to `b` (nodes), if anything.
	std::optional<Hit> struck(v3f a, v3f b, float speed, ServerActiveObject *by);

	Opts o;
};

} // namespace arms
