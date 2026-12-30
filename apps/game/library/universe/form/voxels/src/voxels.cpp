// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/form/voxels/voxels.h"
#include <bit>
#include <istream>
#include <ostream>
#include <string>

namespace voxels {

namespace {
void put16(std::ostream &os, u16 v);
void put32(std::ostream &os, u32 v);
u16 get16(std::istream &is);
u32 get32(std::istream &is);
void putPoint(std::ostream &os, v3f p);
v3f getPoint(std::istream &is);

constexpr u8 VERSION = 3; // 2: its grain and handles (sprint 191); 3: its line of sight (sprint 208)

// the six sides: which way, and the face's corners as offsets from the cell's own corner
struct Side { int dx, dy, dz; std::array<v3f, 4> corners; };
constexpr std::array<Side, 6> SIDES = {{
	{ 1, 0, 0, {{ {1, 0, 0}, {1, 1, 0}, {1, 1, 1}, {1, 0, 1} }} },
	{ -1, 0, 0, {{ {0, 0, 0}, {0, 0, 1}, {0, 1, 1}, {0, 1, 0} }} },
	{ 0, 1, 0, {{ {0, 1, 0}, {0, 1, 1}, {1, 1, 1}, {1, 1, 0} }} },
	{ 0, -1, 0, {{ {0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {0, 0, 1} }} },
	{ 0, 0, 1, {{ {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1} }} },
	{ 0, 0, -1, {{ {0, 0, 0}, {0, 1, 0}, {1, 1, 0}, {1, 0, 0} }} },
}};
} // namespace

Voxels Voxels::make(std::array<u16, 3> size, std::vector<u32> palette, std::vector<u8> cells, Grain grain,
		std::optional<Handles> handles)
{
	if (handles && handles->carry > Carry::LONG)
		throw Error("a carry of " + std::to_string((int)handles->carry) + ": it's held in the hand, as a pistol or as a long gun");
	if (grain != Grain::SIXTEENTH && grain != Grain::THIRTY_SECOND && grain != Grain::SIXTY_FOURTH && grain != Grain::FINEST)
		throw Error(std::to_string((int)grain) + " cells a metre: a grid's are 16, 32, 64 or 128");
	for (u16 s : size)
		if (s < 1 || s > MAX_SIDE)
			throw Error("a side of " + std::to_string(s) + " cells: each is 1 to " + std::to_string(MAX_SIDE));
	if (palette.empty() || palette.size() > MAX_COLOURS)
		throw Error(std::to_string(palette.size()) + " colours: a grid has 1 to " + std::to_string(MAX_COLOURS));
	const size_t n = (size_t)size[0] * size[1] * size[2];
	if (cells.size() != n)
		throw Error(std::to_string(cells.size()) + " cells for a grid of " + std::to_string(n));
	for (u8 c : cells)
		if (c > palette.size())
			throw Error("a cell of colour " + std::to_string(c) + ", past the palette's " + std::to_string(palette.size()));
	return Voxels(size, std::move(palette), std::move(cells), grain, handles);
}

Voxels::Voxels(std::array<u16, 3> size, std::vector<u32> palette, std::vector<u8> cells, Grain grain, std::optional<Handles> handles) :
	m_size(size), m_palette(std::move(palette)), m_cells(std::move(cells)), m_grain(grain), m_handles(handles)
{}

u8 Voxels::at(int x, int y, int z) const
{
	if (x < 0 || y < 0 || z < 0 || x >= m_size[0] || y >= m_size[1] || z >= m_size[2])
		return 0;
	return m_cells[((size_t)z * m_size[1] + y) * m_size[0] + x];
}

void Voxels::serialize(std::ostream &os) const
{
	os.put((char)VERSION);
	os.put((char)m_grain);
	for (u16 s : m_size)
		put16(os, s);
	os.put((char)m_palette.size());
	for (u32 c : m_palette)
		put32(os, c);
	for (u8 c : m_cells)
		os.put((char)c);
	os.put((char)m_handles.has_value());
	if (m_handles) {
		os.put((char)m_handles->carry);
		putPoint(os, m_handles->grip);
		os.put((char)m_handles->support.has_value());
		if (m_handles->support)
			putPoint(os, *m_handles->support);
		os.put((char)m_handles->sight.has_value());
		if (m_handles->sight)
			put32(os, std::bit_cast<u32>(*m_handles->sight));
	}
}

Voxels Voxels::deSerialize(std::istream &is)
{
	if (is.get() != VERSION)
		throw Error("an item's voxels are a version this engine doesn't read");
	const Grain grain = (Grain)(u8)is.get();
	std::array<u16, 3> size;
	for (u16 &s : size)
		s = get16(is);
	const int colours = is.get();
	std::vector<u32> palette(colours < 0 ? 0 : colours);
	for (u32 &c : palette)
		c = get32(is);
	std::vector<u8> cells((size_t)size[0] * size[1] * size[2]);
	for (u8 &c : cells)
		c = (u8)is.get();
	std::optional<Handles> handles;
	if (is.get() == 1) {
		handles.emplace();
		handles->carry = (Carry)(u8)is.get();
		handles->grip = getPoint(is);
		if (is.get() == 1)
			handles->support = getPoint(is);
		if (is.get() == 1)
			handles->sight = std::bit_cast<float>(get32(is));
	}
	if (!is)
		throw Error("an item's voxels end early");
	return make(size, std::move(palette), std::move(cells), grain, handles);
}

bool Voxels::operator==(const Voxels &o) const
{
	return m_size == o.m_size && m_palette == o.m_palette && m_cells == o.m_cells && m_grain == o.m_grain
			&& m_handles.has_value() == o.m_handles.has_value()
			&& (!m_handles || (m_handles->carry == o.m_handles->carry && m_handles->grip == o.m_handles->grip && m_handles->support == o.m_handles->support && m_handles->sight == o.m_handles->sight));
}

std::vector<Face> faces(const Voxels &v)
{
	std::vector<Face> out;
	const auto &s = v.size();
	for (int z = 0; z < s[2]; z++)
	for (int y = 0; y < s[1]; y++)
	for (int x = 0; x < s[0]; x++) {
		const u8 c = v.at(x, y, z);
		if (!c)
			continue;
		for (const Side &side : SIDES) {
			if (v.at(x + side.dx, y + side.dy, z + side.dz))
				continue;
			Face f;
			for (int i = 0; i < 4; i++)
				f.corners[i] = side.corners[i] + v3f(x, y, z);
			f.normal = v3f(side.dx, side.dy, side.dz);
			f.colour = v.palette()[c - 1];
			out.push_back(f);
		}
	}
	return out;
}

namespace {
void put16(std::ostream &os, u16 v) { os.put((char)(v >> 8)); os.put((char)(v & 0xFF)); }
void put32(std::ostream &os, u32 v) { for (int k = 24; k >= 0; k -= 8) os.put((char)((v >> k) & 0xFF)); }
u16 get16(std::istream &is) { const u16 hi = (u8)is.get(); return (u16)(hi << 8 | (u8)is.get()); }
u32 get32(std::istream &is) { u32 v = 0; for (int k = 0; k < 4; k++) v = v << 8 | (u8)is.get(); return v; }
void putPoint(std::ostream &os, v3f p) { for (float f : { p.X, p.Y, p.Z }) put32(os, std::bit_cast<u32>(f)); }
v3f getPoint(std::istream &is)
{
	const float x = std::bit_cast<float>(get32(is)), y = std::bit_cast<float>(get32(is)), z = std::bit_cast<float>(get32(is));
	return v3f(x, y, z);
}
} // namespace

} // namespace voxels
