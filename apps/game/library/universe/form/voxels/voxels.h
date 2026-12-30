// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes.h"
#include <array>
#include <iosfwd>
#include <optional>
#include <stdexcept>
#include <vector>

/*
	Voxels: a hand-sized thing as the world's finest grain sees it (sprint 132). A grid of
	cells (x right, y up, z toward you), each empty or one colour of a small palette: a sixteenth of
	a metre on a side, or a thirty-second for a thing drawn finer (sprint 191), or down to a hundred and
	twenty-eighth for a thing of small parts (sprint 208: a gun's slide, its sights, its magazine). terra makes it from a mod's shape; it's sent with the item's definition, and the
	client draws it in the hand. Pure: no engine, no Irrlicht scene.
*/
namespace voxels {

// What's wrong with a grid that came over the wire or the sidecar.
struct Error : std::runtime_error {
	using std::runtime_error::runtime_error;
};

// How fine a grid's cells are: cells a metre. The world's blocks are sixteenths; a hand-sized thing may be finer.
enum class Grain : u8 { SIXTEENTH = 16, THIRTY_SECOND = 32, SIXTY_FOURTH = 64, FINEST = 128 };

// How a thing's held (sprint 191): in one hand as a tool is, or a gun brought up to the eye, short or long.
enum class Carry : u8 { HAND, PISTOL, LONG };
// Where the hands go on it, in cells from the grid's corner: the right hand's grip, and the left's, if it takes one.
struct Handles
{
	Carry carry = Carry::HAND;
	v3f grip;
	std::optional<v3f> support;
	std::optional<float> sight; // how high the eye looks along it, down its sights; none: its top
};

class Voxels
{
public:
	static constexpr u16 MAX_SIDE = 240;   // not quite two metres at the finest: nothing hand-sized is bigger
	static constexpr size_t MAX_COLOURS = 255;

	// Checked: every side 1..MAX_SIDE, one cell per place, each 0 (empty) or a palette index + 1.
	// Throws Error saying what isn't.
	static Voxels make(std::array<u16, 3> size, std::vector<u32> palette, std::vector<u8> cells, Grain grain = Grain::SIXTEENTH,
			std::optional<Handles> handles = std::nullopt);

	const std::array<u16, 3> &size() const { return m_size; }
	const std::vector<u32> &palette() const { return m_palette; } // 0xRRGGBB
	Grain grain() const { return m_grain; }
	// Where it's held, when its maker said; else the hand finds a grip from its shape (as a tool's is).
	const std::optional<Handles> &handles() const { return m_handles; }
	float perMetre() const { return (float)m_grain; } // cells a metre
	// The cell's colour index + 1, or 0: empty, and everything outside the grid.
	u8 at(int x, int y, int z) const;

	void serialize(std::ostream &os) const;
	static Voxels deSerialize(std::istream &is);   // throws Error

	bool operator==(const Voxels &o) const;

private:
	Voxels(std::array<u16, 3> size, std::vector<u32> palette, std::vector<u8> cells, Grain grain, std::optional<Handles> handles);
	std::array<u16, 3> m_size;
	std::vector<u32> m_palette;
	std::vector<u8> m_cells;   // x fastest, then y, then z
	Grain m_grain;
	std::optional<Handles> m_handles;
};

// One face of a cell that nothing covers: its four corners (counter-clockwise seen from
// outside), which way it faces, and its colour (0xRRGGBB). In cells, from the grid's corner (perMetre() a metre).
struct Face {
	std::array<v3f, 4> corners;
	v3f normal;
	u32 colour;
};

// Every face that shows: a face between two filled cells is never drawn.
std::vector<Face> faces(const Voxels &v);

} // namespace voxels
