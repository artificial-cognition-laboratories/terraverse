// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <cstdint>
#include <string>
#include <vector>

/*
	What an effect is, as data (sprint 183): its emitters, each throwing voxels from a shape, pushed by
	forces, and changing over their lives by curves. Read from JSON (read.h), baked for the step (bake.h).
	Lengths are metres (a node), times seconds, angles radians.
*/
namespace effects {

// How a voxel is drawn: light added to what's behind it (fire, sparks, mana), or a lit cube (ash, ice, rock)
enum class Blend : uint8_t { Glow, Solid };
// Where an emitter's voxels start and which way is out. Each is about the effect's place, turned to its way.
enum class Shape : uint8_t {
	Point,  // at the place; out any way
	Sphere, // inside a ball of `radius`; out from its middle
	Shell,  // on the ball's surface; out from its middle
	Ring,   // on a circle of `radius` round the way; out from its middle
	Disc,   // inside that circle; out from its middle
	Cone,   // at the place; out within `angle` of the way
	Line,   // along the way, `length` of it; out across it
	Bolt,   // along a jagged, forking line the way, `length` of it (or the play's), wandering `radius` from it, made
	        // again each `flicker` s: lightning; out across it
};
// What a voxel does at a solid block: passes through, bounces off, or comes to rest on it
enum class Collide : uint8_t { None, Bounce, Settle };

// A value over a voxel's life, 0 at birth to 1 at death: straight between its keys, held past the ends
struct Key
{
	float at = 0;
	float value = 1;
};
using Curve = std::vector<Key>;
// A colour over its life: linear RGB, 0 to 1 (emission scales it past 1)
struct ColourKey
{
	float at = 0;
	v3f rgb{ 1, 1, 1 };
};
using Gradient = std::vector<ColourKey>;
// Each voxel's own value, drawn evenly between the two
struct Range
{
	float least = 0;
	float most = 0;
};

// What pushes a voxel as it flies
struct Forces
{
	float gravity = 0;    // m/s², down; negative rises (heat, smoke)
	float drag = 0;       // 1/s: the share of its speed lost each second
	float churn = 0;      // m/s²: turbulence, a field that swirls without gathering (curl noise)
	float churn_size = 1; // m: how big its eddies are
	float swirl = 0;      // rad/s: round the effect's way, about its place
	float pull = 0;       // m/s²: toward the effect's place; negative pushes away
};

struct EmitterDef
{
	Shape shape = Shape::Point;
	float radius = 0; // Sphere, Shell, Ring, Disc
	float angle = 0;  // Cone: half its opening
	float length = 0; // Line, Bolt
	float radius_to = -1; // Sphere, Shell, Ring, Disc: the radius it's grown to by the time it stops emitting, from
	                      // `radius` as it starts (negative: it doesn't): a shockwave's ring
	float flicker = 0.08f; // Bolt: s each path lasts
	float rate = 0;     // voxels a second while it emits
	uint32_t burst = 0; // voxels all at once as it starts
	float from = 0;     // s into the effect it starts
	float until = -1;   // s into the effect it stops (negative: the effect's life)
	Range speed{ 0, 0 }; // m/s, out of its shape
	float along = 0;     // m/s, along the effect's way, besides
	float inherit = 0;   // the share of the effect's own motion it's thrown with (a trail's)
	Range life{ 1, 1 };  // s
	Range size{ 0.1f, 0.1f }; // m: a voxel's edge at birth
	Curve grow{ { 0, 1 } };   // its size over its life, as a share of its birth size
	Gradient colour{ { 0, { 1, 1, 1 } } };
	Curve emission{ { 0, 0 } }; // light it gives, over its life: 0 lit only by the world, 1 as bright as its colour,
	                            // more blooms
	Blend blend = Blend::Glow;
	Forces forces;
	Collide collide = Collide::None;
	float bounce = 0.3f; // the share of its speed into a block it leaves with (Bounce)
};

// The light an effect gives the world round it: a point at its place (a bolt's: midway), lighting what's within
// `radius`, its brightness over the effect's life (each time round, looping), fading over `fade` s once it stops
struct LightDef
{
	v3f rgb{ 1, 1, 1 }; // linear
	float radius = 0;   // m; 0: no light
	Curve intensity{ { 0, 1 } };
	float fade = 0.25f;
};

struct EffectDef
{
	std::string name;
	float life = 1;    // s it emits for
	bool loop = false; // emits again from the start, till it's stopped
	LightDef light;
	std::vector<EmitterDef> emitters;
};

} // namespace effects
