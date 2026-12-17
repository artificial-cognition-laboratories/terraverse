// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/genes/genes.h"
#include <vector>

namespace fauna {
struct Preset;

// A bird's genes, in order. Lengths are of its body's (the torso, rump to breast) unless their word says
// otherwise, so a gene means the same on a finch as on a heron.
enum class Bird : uint8_t
{
	Size,      // m, its body's length
	Build,     // slender .. plump
	Legs,      // its leg's length, hip to ankle
	Posture,   // radians: its body held level (a duck) .. upright
	Neck,      // its neck's length
	NeckSet,   // radians: how far its neck rises from its body's line
	NeckCurve, // 0..1: held straight .. drawn into an S
	Head,      // its head's length, beak aside
	Beak,      // of its head's length
	BeakDepth, // of its head's depth: a duck's flat bill .. a finch's cone
	BeakCurve, // radians: how far it turns down (a curlew), or up
	Wings,     // folded, of its body's length
	Tail,      // its tail's length
	TailFan,   // its tail's width, of its body's
	TailSet,   // radians: carried down .. cocked up
	Toes,      // its toes' length
	Hops,      // walks and runs (0) .. hops (1)
	HeadBob,   // 0..1: how far its head holds still as it walks, then thrusts (a pigeon's)
	Count,
};

const std::vector<GeneSpec> &birdGenes();
const std::vector<Preset> &birdPresets();

inline float get(const Creature &c, Bird g)
{
	return c.genes[size_t(g)];
}

} // namespace fauna
