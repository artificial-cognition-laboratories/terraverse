// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/items/grip.h"
#include <cmath>
#include <vector>

namespace grip {

namespace {
constexpr f32 CELLS_PER_UNIT = 16.f;   // as held::mesh
constexpr f32 END = 3.f / CELLS_PER_UNIT;     // how much of the haft's end is the fist's
constexpr f32 INSET = 1.5f / CELLS_PER_UNIT;  // the fist's middle, in from the end
std::vector<v3f> filled(const voxels::Voxels &v);
v3f mean(const std::vector<v3f> &ps);
}

Grip of(const voxels::Voxels &v)
{
	const std::vector<v3f> cells = filled(v);
	if (cells.empty())
		throw voxels::Error("grip: a thing with no cells has nowhere to hold");
	const v3f middle = mean(cells);

	// the long axis in the picture's plane (x, y): the direction the cells spread most
	f32 xx = 0, yy = 0, xy = 0;
	for (const v3f &c : cells) {
		const v3f d = c - middle;
		xx += d.X * d.X; yy += d.Y * d.Y; xy += d.X * d.Y;
	}
	const f32 angle = 0.5f * std::atan2(2 * xy, xx - yy);
	v3f axis(std::cos(angle), std::sin(angle), 0);

	// the head is heavy, so the middle sits toward it: the end farther from it is the haft's
	f32 lo = 0, hi = 0;
	for (const v3f &c : cells) {
		const f32 t = (c - middle).dotProduct(axis);
		lo = std::min(lo, t);
		hi = std::max(hi, t);
	}
	if (hi > -lo) {
		axis = -axis;
		std::swap(lo, hi);
		lo = -lo;
		hi = -hi;
	}
	// now `axis` runs from the haft's end (at lo) toward the head
	std::vector<v3f> end;
	for (const v3f &c : cells)
		if ((c - middle).dotProduct(axis) < lo + END)
			end.push_back(c);
	const v3f at = mean(end) + axis * INSET;

	v3f edge(-axis.Y, axis.X, 0);
	if ((middle - at).dotProduct(edge) < 0)
		edge = -edge;
	return Grip{ at, axis, edge };
}

namespace {
// every filled cell's centre, in the mesh's frame
std::vector<v3f> filled(const voxels::Voxels &v)
{
	const auto &s = v.size();
	const v3f middle(s[0] / 2.f, s[1] / 2.f, s[2] / 2.f);
	std::vector<v3f> out;
	for (int z = 0; z < s[2]; z++)
	for (int y = 0; y < s[1]; y++)
	for (int x = 0; x < s[0]; x++)
		if (v.at(x, y, z))
			out.push_back((v3f(x + 0.5f, y + 0.5f, z + 0.5f) - middle) / CELLS_PER_UNIT);
	return out;
}

v3f mean(const std::vector<v3f> &ps)
{
	v3f sum(0, 0, 0);
	for (const v3f &p : ps)
		sum += p;
	return sum / static_cast<f32>(ps.size());
}
} // namespace

} // namespace grip
