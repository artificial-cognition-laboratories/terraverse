// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/land/plant_merge.h"
#include <algorithm>
#include <optional>
#include <tuple>
#include <unordered_map>

namespace far::faces {

namespace {

// A face's place in its plane: the plane it's on, and where along it (u across, v up or along), each a voxel a step;
// a side's v is its height in blocks, a step `cell`
struct Placed
{
	s32 plane, u, v;
};
Placed placedOf(const PlantMerge::Face &f);
// Whether two faces may share a quad: the same plane and all the mesh carries
bool alike(const PlantMerge::Face &a, const PlantMerge::Face &b);

} // namespace

void PlantMerge::emit(Builder &b, s32 cell)
{
	// in order by what must match, then by plane and place: a merge's candidates are neighbours in it
	std::sort(m_faces.begin(), m_faces.end(), [](const Face &a, const Face &c) {
		const u32 la = a.colour.toSColor().color, lc = c.colour.toSColor().color;
		const Placed pa = placedOf(a), pc = placedOf(c);
		return std::tie(a.f, a.quarter, la, a.lit, a.floor, pa.plane, pa.v, pa.u) <
				std::tie(c.f, c.quarter, lc, c.lit, c.floor, pc.plane, pc.v, pc.u);
	});
	// each face by its place, for its neighbours to be found
	const auto key = [](far::Face f, s32 plane, s32 u, s32 v) {
		return (((int64_t)f * 4096 + (plane + 2048)) * 65536 + (u + 32768)) * 65536 + (v + 32768);
	};
	std::unordered_map<int64_t, size_t> at;
	at.reserve(m_faces.size());
	for (size_t k = 0; k < m_faces.size(); k++) {
		const Placed p = placedOf(m_faces[k]);
		at[key(m_faces[k].f, p.plane, p.u, p.v)] = k;
	}
	std::vector<bool> used(m_faces.size(), false);
	const auto free = [&](const Face &like, s32 plane, s32 u, s32 v) -> std::optional<size_t> {
		const auto found = at.find(key(like.f, plane, u, v));
		if (found == at.end() || used[found->second] || !alike(m_faces[found->second], like))
			return std::nullopt;
		return found->second;
	};
	for (size_t k = 0; k < m_faces.size(); k++) {
		if (used[k])
			continue;
		const Face &first = m_faces[k];
		const Placed p = placedOf(first);
		const s32 dv = first.f == UP || first.f == DOWN ? 1 : cell;
		// as wide as it runs along u, then as many rows of that width up v
		s32 wide = 1;
		while (free(first, p.plane, p.u + wide, p.v))
			wide++;
		s32 rows = 1;
		for (;; rows++) {
			bool whole = true;
			for (s32 w = 0; w < wide && whole; w++)
				whole = free(first, p.plane, p.u + w, p.v + rows * dv).has_value();
			if (!whole)
				break;
		}
		for (s32 r = 0; r < rows; r++)
			for (s32 w = 0; w < wide; w++)
				used[at[key(first.f, p.plane, p.u + w, p.v + r * dv)]] = true;
		// its box: the first voxel's, stretched over the rest
		s32 i0 = first.i, i1 = first.i, j0 = first.j, j1 = first.j, ytop = first.y;
		if (first.f == UP || first.f == DOWN) {
			i1 += wide - 1;
			j1 += rows - 1;
		} else {
			ytop += (rows - 1) * cell;
			(first.f == EAST || first.f == WEST ? j1 : i1) += wide - 1;
		}
		v3f corner[4];
		cornersOf(first.f, (float)(i0 * cell) - 0.5f, (float)((i1 + 1) * cell) - 0.5f, (float)first.y - 0.5f,
				(float)(ytop + cell) - 0.5f, (float)(j0 * cell) - 0.5f, (float)((j1 + 1) * cell) - 0.5f, corner);
		b.quarter = first.quarter;
		b.cell_at = first.cell_at;
		b.plant_floor = first.floor;
		const float lit[4] = { first.lit, first.lit, first.lit, first.lit };
		b.quad(corner, first.f, lit, first.colour);
	}
	m_faces.clear();
}

void cornersOf(Face f, float x0, float x1, float y0, float y1, float z0, float z1, v3f (&out)[4])
{
	switch (f) { // (as Builder::side winds a side: bottom, top, top, bottom)
	case UP:    out[0] = { x0, y1, z0 }; out[1] = { x0, y1, z1 }; out[2] = { x1, y1, z1 }; out[3] = { x1, y1, z0 }; break;
	case DOWN:  out[0] = { x0, y0, z0 }; out[1] = { x1, y0, z0 }; out[2] = { x1, y0, z1 }; out[3] = { x0, y0, z1 }; break;
	case EAST:  out[0] = { x1, y0, z0 }; out[1] = { x1, y1, z0 }; out[2] = { x1, y1, z1 }; out[3] = { x1, y0, z1 }; break;
	case WEST:  out[0] = { x0, y0, z1 }; out[1] = { x0, y1, z1 }; out[2] = { x0, y1, z0 }; out[3] = { x0, y0, z0 }; break;
	case NORTH: out[0] = { x1, y0, z1 }; out[1] = { x1, y1, z1 }; out[2] = { x0, y1, z1 }; out[3] = { x0, y0, z1 }; break;
	default:    out[0] = { x0, y0, z0 }; out[1] = { x0, y1, z0 }; out[2] = { x1, y1, z0 }; out[3] = { x1, y0, z0 }; break;
	}
}

namespace {

Placed placedOf(const PlantMerge::Face &f)
{
	switch (f.f) {
	case UP:
	case DOWN: return { f.y, f.i, f.j };
	case EAST:
	case WEST: return { f.i, f.j, f.y };
	default:   return { f.j, f.i, f.y };
	}
}

bool alike(const PlantMerge::Face &a, const PlantMerge::Face &b)
{
	return a.f == b.f && a.quarter == b.quarter && a.lit == b.lit && a.floor == b.floor &&
			a.colour.toSColor().color == b.colour.toSColor().color;
}

} // namespace

} // namespace far::faces
