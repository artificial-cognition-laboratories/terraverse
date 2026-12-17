// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/world/generate/land/terra_column.h"
#include "library/universe/worlds/gen/flora/floragen/forest/forest.h"
#include <array>
#include <shared_mutex>
#include <unordered_map>

namespace far {

class Stands;

/*
	What grows over a far cell, mixed: a cell is many of the generator's spots, so it shows every plant drawn there
	as much as they're drawn (terra::growing), never one spot's draw for all of it. One spot's, taken by the cells
	round it, made the land a quilt of squares from afar, each one random lineage's colour (sprint 152).
*/
class Kinds
{
public:
	struct Opts
	{
		const flora::Forest &forest;
		const Stands &stands;
	};
	explicit Kinds(Opts o);

	struct Mix
	{
		// the plants between the trees: their leaves' colour, and how often a spot of them grows one (0..1)
		u32 under = 0; // 0xRRGGBB
		float under_of = 0;
		// the trees' crowns: their area a tree (as a footprint's; a spot without one counts none), their mean lowest
		// and highest over the ground, their leaves' colour
		float area = 0, low = 0, high = 0;
		u32 leaf = 0; // 0xRRGGBB
		float trees_of = 0;
		// its main kinds of tree, each its crown's colour from above and its share of the trees (the most KINDS):
		// a coarse voxel's one of them (pick), so a forest of three colours reads as three from afar, never their mean
		// (a purple, a teal and a green kind averaged grey: the far forest lost its colour, sprint 168)
		static constexpr size_t KINDS = 4;
		struct Kind
		{
			u32 colour; // 0xRRGGBB
			float share;
		};
		std::array<Kind, KINDS> kinds{};
		size_t count = 0;
		// one kind by `roll` (0..1), each as often as its share; its mean leaf if it has none
		u32 pick(float roll) const;
	};
	// The mix at a place (x, z: its planet::Atlas::Spot), read every `spacing` blocks (terra::growing)
	Mix at(const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z, int32_t spacing) const;
	// Mixes weighed together (a cell between the places read: each their weight, summing to 1), each by what of it
	// grows
	static Mix between(const Mix *mixes, const float *weights, size_t n);

private:
	struct Plant
	{
		flora::Colours colours;
		float height; // blocks
	};
	// a plant's look by its id, worked out once (flora::traits is dear; a place mixes a dozen)
	Plant plantOf(uint32_t id) const;

	Opts o;
	mutable std::shared_mutex m_lock;
	mutable std::unordered_map<uint32_t, Plant> m_plants;
};

} // namespace far
