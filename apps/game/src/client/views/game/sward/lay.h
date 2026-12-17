// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/plants/place.h"
#include "library/universe/worlds/sim/flora/sward/sward.h"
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
	(as thick as it stands), each somewhere in its node by a roll of where it
	is, turned, as tall as its sward give or take, on the ground as it's
	drawn there, lit as a plant there is. From the blocks round it, held
	(blocks::Around), never the map: a worker's, as plants::Place.
*/
class Lay
{
public:
	struct Opts
	{
		const NodeDefManager *ndef;
		const planet::Atlas *atlas; // the planet's (none off one)
	};
	explicit Lay(Opts o);

	// The most tufts a node of the thickest sward has
	static constexpr int MOST = 12;

	// Its swards (each its ground node in the block) as tufts; none where something stands on the ground over one
	std::vector<Tuft> block(v3s16 bp, const std::vector<std::pair<v3s16, Sward>> &swards, const blocks::Around &around) const;

private:
	Opts o;
	plants::Place m_place;
};

} // namespace sward
