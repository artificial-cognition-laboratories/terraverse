// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes.h"
#include <array>
#include <iosfwd>
#include <stdexcept>
#include <vector>

/*
	Voxels: a hand-sized thing as the world's finest grain sees it (sprint 132). A grid of
	sixteenth-metre cells (x right, y up, z toward you), each empty or one colour of a small
	palette. terra makes it from a mod's shape; it's sent with the item's definition, and the
	client draws it in the hand. Pure: no engine, no Irrlicht scene.
*/
namespace voxels {

// What's wrong with a grid that came over the wire or the sidecar.
struct Error : std::runtime_error {
	using std::runtime_error::runtime_error;
};

class Voxels
{
public:
	static constexpr u16 MAX_SIDE = 64;    // four metres: nothing hand-sized is bigger
	static constexpr size_t MAX_COLOURS = 255;

	// Checked: every side 1..MAX_SIDE, one cell per place, each 0 (empty) or a palette index + 1.
	// Throws Error saying what isn't.
	static Voxels make(std::array<u16, 3> size, std::vector<u32> palette, std::vector<u8> cells);

	const std::array<u16, 3> &size() const { return m_size; }
	const std::vector<u32> &palette() const { return m_palette; } // 0xRRGGBB
	// The cell's colour index + 1, or 0: empty, and everything outside the grid.
	u8 at(int x, int y, int z) const;

	void serialize(std::ostream &os) const;
	static Voxels deSerialize(std::istream &is);   // throws Error

	bool operator==(const Voxels &o) const;

private:
	Voxels(std::array<u16, 3> size, std::vector<u32> palette, std::vector<u8> cells);
	std::array<u16, 3> m_size;
	std::vector<u32> m_palette;
	std::vector<u8> m_cells;   // x fastest, then y, then z
};

// One face of a cell that nothing covers: its four corners (counter-clockwise seen from
// outside), which way it faces, and its colour (0xRRGGBB). In cells, from the grid's corner.
struct Face {
	std::array<v3f, 4> corners;
	v3f normal;
	u32 colour;
};

// Every face that shows: a face between two filled cells is never drawn.
std::vector<Face> faces(const Voxels &v);

} // namespace voxels
