// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/genes/genes.h"
#include <vector>

namespace fauna {
struct Preset;

// The four-legged plan's genes, in order (QUADRUPED_GENES). Lengths are of the shoulder's height
// unless their word says otherwise, so a gene means the same on a hare as on a horse.
enum class Q : uint8_t
{
	Shoulder,  // m, the top of its back over its front feet
	Build,     // slender .. stocky
	Legs,      // its legs' length, of the shoulder's height
	Length,    // its torso's, shoulder to hip
	Stance,    // on its soles (a bear) .. its toes (a wolf) .. its toenails (a deer)
	Slope,     // its hips lower than its shoulders (+), or higher (−)
	Flex,      // how far its spine bends at a gallop
	Neck,      // its neck's length
	NeckSet,   // radians: how far its neck rises from level
	Head,      // its head's length
	Snout,     // of the head, how much is snout
	Ears,      // their length, of the head's
	EarSet,    // radians: out sideways .. straight up
	Tail,      // its length, of the torso's
	TailGirth, // its root's half-width
	Paws,      // a foot's length, of the leg's
	Sprawl,    // its legs under it (a mammal) .. out to its sides (a lizard)
	Horns,     // their length, of its head's (0: none)
	HornCurve, // radians: how far each curls back along its length (a ram's, round)
	HornSpread,// radians: up together .. out to its sides (an ox's)
	HornSet,   // radians: rising straight up .. swept back
	Antlers,   // a smooth horn .. a branching antler, its tines
	Tusks,     // their length, of its head's, from its jaw (0: none; sprint 195)
	TuskCurve, // radians: how far each curls up along its length (a mammoth's, round)
	Trunk,     // its length, of its head's, hanging from its snout (0: none)
	Shag,      // 0..1: smooth .. fur standing out past its body, in tufts
	Frost,     // 0..1: bare .. snow and ice caked on its upper surfaces
	Count,
};

// The genes, one each in Q's order.
const std::vector<GeneSpec> &quadrupedGenes();
const std::vector<Preset> &quadrupedPresets();

// The value of `q` in a four-legged creature's genes.
inline float get(const Creature &c, Q q)
{
	return c.genes[size_t(q)];
}

} // namespace fauna
