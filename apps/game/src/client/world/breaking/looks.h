// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/state/map/block/mapnode.h"
#include <SColor.h>
#include <array>
#include <string>
#include <unordered_map>

class ITextureSource;
class NodeDefManager;

namespace breaking {

/*
	What a chip looks like (sprint 155): the colour of the sixteenth it was. A node's 16-pixel face is its
	sixteen sixteenths across, so a cell's colour is exactly a texel: from a side's picture where the cell is
	on the node's outside (a trunk's bark), from its top's within (the wood under it). Each block's pictures
	read once, on the CPU, and coloured as the block's drawn: by its palette's colour at its param2 (a tree's
	wood is grey, tinted by its species), or its own colour.
*/
class Looks
{
public:
	struct Opts
	{
		const NodeDefManager *ndef;
		ITextureSource *textures;
	};
	explicit Looks(Opts o) : o(o) {}

	video::SColor of(content_t content, u8 param2, v3s16 in);

private:
	using Face = std::array<video::SColor, 16 * 16>; // texel (x, y): [y * 16 + x], y down
	struct Pictures
	{
		Face side, top;
		const std::vector<video::SColor> *palette; // by param2, if it's coloured so; null: `colour`
		video::SColor colour;
	};
	const Pictures &pictures(content_t content);
	// A tile's picture at 16 × 16 (nearest), or its one colour where it can't be read (logged once).
	Face face(const std::string &tile, const std::string &block);

	Opts o;
	std::unordered_map<content_t, Pictures> m_read;
};

} // namespace breaking
