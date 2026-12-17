// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/genes/genes.h"

namespace flora {

// What a piece of a plant is made of. Every decision on a part reads PARTS.
enum class Part : uint8_t { Wood, Branch, Leaf, Flesh, Flower, Vein, Fruit, Count };

// Which of a plant's colours a part takes.
enum class Tone : uint8_t { Bark, Leaf, Vein, Bloom, Fruit };

struct PartInfo
{
	const char *name;
	uint8_t rank;   // where two fall on one voxel, the higher shows through
	uint8_t weight; // what it counts for when a block holds several (the woody hold it up)
	// what a fine cell of it counts for in the look of a coarser voxel it's in, against a leaf's (sprint 174): bloom
	// and fruit stand out, so a few colour a voxel; a twig among leaves doesn't (by rank, every coarse cell a branch
	// passed through was bark, and a crown far off was striped grey where its twigs came through its leaves)
	uint8_t shows;
	Tone tone;
};
constexpr PartInfo PARTS[(int)Part::Count] = {
	{ "wood", 5, 4, 1, Tone::Bark },
	{ "branch", 3, 4, 1, Tone::Bark },
	{ "leaf", 1, 1, 1, Tone::Leaf },
	{ "flesh", 2, 2, 1, Tone::Leaf },
	{ "flower", 4, 2, 2, Tone::Bloom },
	{ "vein", 1, 1, 1, Tone::Vein },
	{ "fruit", 4, 2, 2, Tone::Fruit },
};
constexpr const PartInfo &info(Part part) { return PARTS[(int)part]; }

// A part's colour, of a plant's colours.
constexpr uint32_t colourOf(Part part, const Colours &c)
{
	switch (info(part).tone) {
	case Tone::Bark: return c.bark;
	case Tone::Vein: return c.vein;
	case Tone::Bloom: return c.bloom;
	case Tone::Fruit: return c.fruit;
	default: return c.leaf;
	}
}

} // namespace flora
