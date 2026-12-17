// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/derive/shade.h"
#include <climits>
#include <cstdint>
#include <algorithm>
#include <cmath>

namespace flora::mesh::shade {

namespace {

// Tuning, by eye (bun shots:look, then in game)
constexpr float OVER = 2.0f;    // blocks over a corner its cover is counted in
constexpr float SPREAD = 0.5f;  // blocks either side the columns it's counted in are (the sky's wide, not a column)
constexpr float THROUGH = 1.2f; // light lost a block of the plant's cells over it (by e^−this): leaves let some by
constexpr float DARKEST = 0.35f; // the most a corner's darkened: in a crown's heart the sky still reaches a little
// how tall a plant is shaded in full: a lower one's lighter by its height (a fern's fronds are thin and the light comes
// in from the side; next to the ground it stands on, shaded as a crown it read darker, sprint 160)
constexpr float FULL = 3.0f;

constexpr int32_t COARSE = 4; // cells a block the cover's counted in: it's what's over a corner a block or two, not a leaf

// The plant's cells summed into a coarse dense grid, each column's running total upward: how many blocks deep the plant
// is over a point, in constant time (a sorted column of a crown's million cells each was ten times its meshing)
class Columns
{
public:
	explicit Columns(const Laid &laid);
	// blocks of the plant (its cells' volume over the column's area) over coarse cell (x, y, z), to y + up
	float over(int32_t x, int32_t y, int32_t z, int32_t up) const;
	int32_t coarse(float blocks) const { return (int32_t)std::floor(blocks * COARSE); }
	float height() const { return (float)m_dims[1] / COARSE; } // blocks

private:
	int32_t m_lo[3]{}, m_dims[3]{};
	std::vector<float> m_sum; // by column (x fastest, then z), each its running total from its foot: m_dims[1] + 1 each
	size_t column(int32_t x, int32_t z) const { return ((size_t)(z - m_lo[2]) * m_dims[0] + (x - m_lo[0])) * (m_dims[1] + 1); }
};

float shadeAt(const Columns &columns, const std::array<float, 3> &at);

} // namespace

void apply(std::vector<Quad> &quads, const Laid &laid)
{
	if (quads.empty())
		return;
	const Columns columns(laid);
	const float strength = std::min(1.f, columns.height() / FULL);
	for (Quad &q : quads) {
		std::array<float, 3> middle{ 0, 0, 0 };
		for (const auto &c : q.corner)
			for (int a = 0; a < 3; a++)
				middle[a] += c[a] / 4;
		for (int k = 0; k < 4; k++) {
			// the cell in front of the face at this corner: half a cell out along its normal, a quarter cell in
			// from the corner toward its middle (a corner's on the cells' edges: nudged into the one it's of)
			std::array<float, 3> at;
			for (int a = 0; a < 3; a++) {
				const float in = middle[a] - q.corner[k][a];
				at[a] = q.corner[k][a] + q.normal[a] * 0.5f * laid.size + (in > 0 ? 0.25f : in < 0 ? -0.25f : 0) * laid.size;
			}
			q.shade[k] = 1 - strength * (1 - shadeAt(columns, at));
		}
	}
}

namespace {

Columns::Columns(const Laid &laid)
{
	// the coarse cells a cell covers, each axis's first and last: a cell coarser than a coarse cell (2 or 1 voxels a
	// block) spread over all it covers. Put all in the one its middle's in, a coarse crown's every top read as under
	// a block of leaves at 16 times their depth and went dark, its sides lit: shaded from the wrong sides (sprint 178)
	const auto span = [&](const Cell &c, int a) {
		const int32_t from = (int32_t)std::floor((laid.origin[a] + c[a] * laid.size) * COARSE + 1e-4f);
		const int32_t to = (int32_t)std::ceil((laid.origin[a] + (c[a] + 1) * laid.size) * COARSE - 1e-4f) - 1;
		return std::pair<int32_t, int32_t>{ from, std::max(from, to) };
	};
	int32_t hi[3];
	for (int a = 0; a < 3; a++) {
		m_lo[a] = INT32_MAX;
		hi[a] = INT32_MIN;
	}
	laid.cells.each([&](const Cell &c, Part) {
		for (int a = 0; a < 3; a++) {
			const auto [from, to] = span(c, a);
			m_lo[a] = std::min(m_lo[a], from);
			hi[a] = std::max(hi[a], to);
		}
	});
	if (laid.cells.empty())
		return;
	for (int a = 0; a < 3; a++)
		m_dims[a] = hi[a] - m_lo[a] + 1;
	m_sum.assign((size_t)m_dims[0] * m_dims[2] * (m_dims[1] + 1), 0.f);
	// a cell's volume over a coarse column's area: the blocks deep it makes the plant there, shared by what it covers
	const float deep = laid.size * laid.size * laid.size * COARSE * COARSE;
	laid.cells.each([&](const Cell &c, Part) {
		const auto [x0, x1] = span(c, 0);
		const auto [y0, y1] = span(c, 1);
		const auto [z0, z1] = span(c, 2);
		const float each = deep / (float)((x1 - x0 + 1) * (y1 - y0 + 1) * (z1 - z0 + 1));
		for (int32_t z = z0; z <= z1; z++)
			for (int32_t x = x0; x <= x1; x++)
				for (int32_t y = y0; y <= y1; y++)
					m_sum[column(x, z) + (y - m_lo[1]) + 1] += each;
	});
	for (size_t col = 0; col < m_sum.size(); col += m_dims[1] + 1)
		for (int32_t y = 1; y <= m_dims[1]; y++)
			m_sum[col + y] += m_sum[col + y - 1];
}

float Columns::over(int32_t x, int32_t y, int32_t z, int32_t up) const
{
	if (m_sum.empty() || x < m_lo[0] || z < m_lo[2] || x >= m_lo[0] + m_dims[0] || z >= m_lo[2] + m_dims[2])
		return 0;
	// cells y + 1 to y + up of the column: its totals at y + up and at y, each held to the column
	const auto total = [&](int32_t to) { return m_sum[column(x, z) + std::clamp(to - m_lo[1] + 1, 0, m_dims[1])]; };
	return total(y + up) - total(y);
}

// How much sky reaches a point (blocks) past the plant: by the mean depth of its cells over it, in a spread of columns
float shadeAt(const Columns &columns, const std::array<float, 3> &at)
{
	const int32_t x = columns.coarse(at[0]), y = columns.coarse(at[1]), z = columns.coarse(at[2]);
	const int32_t up = (int32_t)std::lround(OVER * COARSE), spread = std::max(1, (int32_t)std::lround(SPREAD * COARSE));
	float depth = 0;
	for (int dz = -1; dz <= 1; dz++)
		for (int dx = -1; dx <= 1; dx++)
			depth += columns.over(x + dx * spread, y, z + dz * spread, up) / 9;
	return std::max(DARKEST, std::exp(-THROUGH * depth));
}

} // namespace

} // namespace flora::mesh::shade
