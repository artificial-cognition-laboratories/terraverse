// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstdint>
#include <string>
#include <vector>

/*
	What a creature is, as numbers: its body plan (the layout: four legs, a
	bird, a fish), the plan's genes (everything inside the layout:
	proportions, build, stance) and its coat. Nothing here knows "deer" or
	"wolf": they're presets, corners of a plan's gene space.
*/
namespace fauna {

// A body plan: the layout, written by hand. Each is a row of PLANS (plan/plan.h).
enum class Plan : uint8_t
{
	Quadruped,
	Bird,
	Biped, // two legs, upright, with arms
};

// One gene of a plan: its id (what the lab and candidates.json call it), its range and its word.
struct GeneSpec
{
	const char *id;
	const char *label; // its name, to show
	const char *group; // which part of the body it shapes
	float lo, hi;
	const char *unit; // "m", "rad", "" for a share
	const char *word; // what it means, from lo to hi
};

// Where on the body a surface is, for its colour.
enum class Region : uint8_t
{
	Back,  // the body and neck: the back's colour on top, the belly's beneath
	Legs,
	Face,
	Ears,
	Tail,
	Feet,  // hooves, pads; a bird's bare legs and toes
	Nose,  // a nose; a bird's beak (the bare parts' colour, as its feet)
	Wings, // a bird's wings and tail: the back's colour throughout
};
constexpr size_t REGIONS = 8;

// Colours, 0xRRGGBB.
struct Coat
{
	uint32_t back, belly, legs, face, feet;
};

struct Creature
{
	Plan plan;
	std::vector<float> genes; // as the plan's genes, one each, in their order
	Coat coat;
};

// A creature's individual: its genes moved a little each (a few percent of their range), by its
// seed. Individual 0 is the creature itself.
Creature individual(const Creature &c, uint32_t seed);

} // namespace fauna
