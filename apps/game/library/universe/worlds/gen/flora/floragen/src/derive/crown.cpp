// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/derive/crown.h"
#include <algorithm>
#include <map>

namespace flora {

namespace {

// the share of a cell's area of fine voxels that fills it: a sheet's, as the drawn crown's (derive/mesh.cpp SHEET, 0.4)
constexpr int32_t SHEET_OF = 2, SHEET_IN = 5;
// the share of its cells left out, of 65536: a crown seen through (as plants_leaf_gaps' default drew it, 0.3)
constexpr uint32_t GAPS = 19661;
constexpr int64_t SIXTEENTHS = 16; // a block's

int32_t quarterOf(int64_t sixteenths_fix);
bool gap(const std::array<int32_t, 3> &c);

} // namespace

std::vector<CrownCell> crown(const Graph &g)
{
	std::vector<CrownCell> out;
	if (g.leaves.empty())
		return out;
	const int64_t per = SIXTEENTHS / g.grain; // sixteenths a voxel spans (grains: 2, 4 or 16)
	const int64_t quarter = SIXTEENTHS / CROWN_GRAIN;
	// each voxel's middle in sixteenths (x and z from the foot's middle, y from its floor: as the map's wood is cut,
	// terra_flora.cpp cutOf); a voxel a quarter or bigger fills every cell it covers, a finer one counts toward its own
	std::map<std::array<int32_t, 3>, int32_t> tally;
	const int32_t full = per >= quarter ? 1 : std::max<int32_t>(1, (int32_t)((quarter / per) * (quarter / per) * SHEET_OF + SHEET_IN / 2) / SHEET_IN);
	for (const Graph::Leaf &l : g.leaves)
		for (const leaf::Cell &c : leaf::cells(g.leaf, l.at, l.out, l.size)) {
			if (c.part != Part::Leaf && c.part != Part::Vein)
				continue;
			const int64_t at[3] = { (int64_t)c.at.x * per, (int64_t)c.at.y * per + per * ONE / 2, (int64_t)c.at.z * per };
			if (per < quarter) {
				tally[{ quarterOf(at[0]), quarterOf(at[1]), quarterOf(at[2]) }]++;
				continue;
			}
			const int64_t half = per * ONE / 2;
			int32_t lo[3], hi[3];
			for (int k = 0; k < 3; k++) {
				lo[k] = quarterOf(at[k] - half);
				hi[k] = quarterOf(at[k] + half - 1);
			}
			for (int32_t y = lo[1]; y <= hi[1]; y++)
				for (int32_t z = lo[2]; z <= hi[2]; z++)
					for (int32_t x = lo[0]; x <= hi[0]; x++)
						tally[{ x, y, z }] = full;
		}
	const std::array<int32_t, 3> *fullest = nullptr;
	int32_t most = 0;
	for (const auto &[c, n] : tally) {
		if (n > most) {
			most = n;
			fullest = &c;
		}
		if (n >= full && !gap(c))
			out.push_back({ (int16_t)c[0], (int16_t)c[1], (int16_t)c[2] });
	}
	if (out.empty() && fullest) // (a crown of a few leaves: its fullest cell, never none)
		out.push_back({ (int16_t)(*fullest)[0], (int16_t)(*fullest)[1], (int16_t)(*fullest)[2] });
	std::sort(out.begin(), out.end());
	return out;
}

namespace {

int32_t quarterOf(int64_t sixteenths_fix)
{
	const int64_t q = (SIXTEENTHS / CROWN_GRAIN) * ONE;
	return (int32_t)(sixteenths_fix >= 0 ? sixteenths_fix / q : -((-sixteenths_fix + q - 1) / q));
}

bool gap(const std::array<int32_t, 3> &c)
{
	uint32_t h = (uint32_t)c[0] * 73856093u ^ (uint32_t)c[1] * 19349663u ^ (uint32_t)c[2] * 83492791u;
	h ^= h >> 13;
	h *= 0x5bd1e995u;
	h ^= h >> 15;
	return (h & 0xffff) < GAPS;
}

} // namespace

} // namespace flora
