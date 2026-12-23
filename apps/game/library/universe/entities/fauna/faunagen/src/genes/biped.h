// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/genes/genes.h"
#include <vector>

namespace fauna {
struct Preset;

// A two-legged walker's genes (upright, with arms: the walking dead, and what's like them), in order. Lengths are of
// its height unless their word says otherwise, so a gene means the same on a short one as a tall one.
enum class Biped : uint8_t
{
	Height, // m, standing straight
	Build,  // slender .. heavy
	Gaunt,  // fleshed .. bare bones
	Legs,   // its legs' length
	Hunch,  // radians: its trunk upright .. bent forward
	Arms,   // its arms' length
	Reach,  // its arms hanging .. held out ahead of it
	Head,   // its head's height
	Neck,   // its neck's length
	Lurch,  // 0..1: it walks steadily .. lurches, its head lolling, slow
	Shag,   // 0..1: smooth .. fur standing out past its body, in tufts (sprint 195)
	Frost,  // 0..1: bare .. snow and ice caked on its upper surfaces
	Count,
};

const std::vector<GeneSpec> &bipedGenes();
const std::vector<Preset> &bipedPresets();

inline float get(const Creature &c, Biped g)
{
	return c.genes[size_t(g)];
}

} // namespace fauna
