// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/plants/place.h"
#include "src/client/views/game/sward/herb.h"
#include "library/universe/worlds/sim/flora/sward/sward.h"
#include "src/client/views/game/plants/cells.h"
#include <optional>
#include <vector>

namespace sward {

// One tuft as it stands: its mesh's units (blocks from its foot) to its block's mesh coordinates, which grass (its
// mesh, the catalogue's), its light, and its rank among its node's (0..1: the further off, the fewer drawn, the
// highest ranks first to go)
struct Tuft
{
	core::matrix4 local;
	u32 forest, id;
	video::SColor light;
	float rank;
};

/*
	A block's grass laid out as tufts (sprint 170): each sward a few tufts
	(as thick as it stands), each in its own cell of its node, squared to it:
	the node one plant a block across, or four quarters, each one plant half a
	block across or four a quarter (2026-12-22: the game's sizes; which, by
	how tall its grass grows here, rolled for each). A tuft's mesh is made to
	fit a block (plants::Catalogue::fitted), so it's drawn its cell's size and
	never overlaps the next. On the ground as it's drawn there, lit as a plant there is. From the blocks round it, held
	(blocks::Around), never the map: a worker's, as plants::Place.
*/
class Lay
{
public:
	struct Opts
	{
		const NodeDefManager *ndef;
		const planet::Atlas *atlas; // the planet's (none off one)
		const flora::Forests &forests; // a small plant's size: the cell it takes, the grass round it (plants::cells)
	};
	// A sward to lay: its ground node in the block, and the small plant standing on it, if one does
	struct Ground
	{
		v3s16 rel;
		Sward sward;
		std::optional<sprig::Sprig> plant;
	};
	explicit Lay(Opts o);

	// The most tufts a node has: sixteen, each in a quarter-block cell
	static constexpr int MOST = 16;

	// Its swards (each its ground node in the block) as tufts; none where something stands on the ground over one
	std::vector<Tuft> block(v3s16 bp, const std::vector<Ground> &swards, const blocks::Around &around) const;
	// Its small plants (sward::Herb, each standing in the block) as tufts of their sprites: forest HERBS, id the node
	std::vector<Tuft> herbs(v3s16 bp, const std::vector<Herb> &herbs, const blocks::Around &around) const;
	static constexpr u32 HERBS = 0xFFFFFFFFu;

private:
	Opts o;
	plants::Place m_place;
};

} // namespace sward
