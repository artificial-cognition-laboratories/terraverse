// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/derive/bones.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/beams.h"
#include <algorithm>
#include <cmath>

namespace flora::bones {

namespace {

// Pa: how hard a stem is to bend. Lower than real wood's (10 GPa): realism serves play, and a stem the
// size a voxel world draws it is far thicker than its real one, so it'd never move
const float WOOD = 2e7f, GREEN = 1e6f;
const float WOOD_DENSITY = 600, GREEN_DENSITY = 300; // kg/m³
const float LEAF_MASS = 0.15f;                       // kg a square metre of leaf
const float MIDRIB = 0.08f;                          // a large leaf's midrib, square, across: of its length

F3 sub(F3 a, F3 b) { return { a[0] - b[0], a[1] - b[1], a[2] - b[2] }; }
float length(F3 a) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); }

} // namespace

F3 place(const Graph &graph, V v)
{
	const float g = (float)graph.grain;
	return { v.x / 65536.f / g, (v.y / 65536.f + 0.5f) / g, v.z / 65536.f / g };
}

std::vector<Bone> of(const Graph &graph)
{
	const std::vector<Beam> all = beams(graph);
	const Finder find(graph);
	const float g = (float)graph.grain;
	std::vector<Bone> out;
	for (const Beam &b : all) {
		const Graph::Axis &axis = graph.axes[b.axis];
		Bone bone{};
		// the bone before it on its axis, or where its axis leaves its parent's
		bone.parent = b.first > 0 ? find.at(b.axis, b.first) : axis.parent >= 0 ? find.at(axis.parent, axis.joint + 1) : -1;
		bone.pivot = place(graph, b.from);
		bone.tip = place(graph, b.to);
		bone.half = b.half / 65536.f / g;
		const float l = std::max(length(sub(bone.tip, bone.pivot)), 0.01f), side = 2 * bone.half;
		const bool green = b.part != Part::Wood;
		bone.stiffness = 3 * (green ? GREEN : WOOD) * (side * side * side * side / 12) / l;
		bone.mass = side * side * l * (green ? GREEN_DENSITY : WOOD_DENSITY);
		bone.reach = l;
		bone.leaves = { (bone.pivot[0] + bone.tip[0]) / 2, (bone.pivot[1] + bone.tip[1]) / 2, (bone.pivot[2] + bone.tip[2]) / 2 };
		bone.solid = solid(b, graph.grain);
		out.push_back(bone);
	}
	// the large leaves' own: a blade from its stalk along its way, held by its midrib
	for (size_t i = 0; i < graph.leaves.size(); i++) {
		if (!find.own(i))
			continue;
		const Graph::Leaf &l = graph.leaves[i];
		const float size = l.size / 65536.f / g, width = graph.leaf.width / 65536.f;
		Bone bone{};
		bone.parent = find.at(l.axis, l.point + 1);
		bone.pivot = place(graph, l.at);
		for (int k = 0; k < 3; k++)
			bone.tip[k] = bone.pivot[k] + size * (k == 0 ? l.out.x : k == 1 ? l.out.y : l.out.z) / 65536.f;
		bone.half = std::max(size * width * 0.5f, 0.05f);
		const float rib = MIDRIB * size;
		bone.stiffness = 3 * GREEN * (rib * rib * rib * rib / 12) / size;
		bone.mass = LEAF_MASS * size * size * width;
		bone.reach = size;
		bone.leaves = { (bone.pivot[0] + bone.tip[0]) / 2, (bone.pivot[1] + bone.tip[1]) / 2, (bone.pivot[2] + bone.tip[2]) / 2 };
		bone.solid = false;
		out.push_back(bone);
	}
	// each bone's small leaves: their middle, their spread and their mass
	std::vector<std::vector<std::pair<F3, float>>> borne(out.size());
	for (size_t i = 0; i < graph.leaves.size(); i++) {
		const Graph::Leaf &l = graph.leaves[i];
		const int32_t on = find.at(l.axis, l.point + 1);
		if (on < 0 || find.own(i))
			continue;
		borne[on].push_back({ place(graph, l.at), l.size / 65536.f / g });
	}
	for (size_t i = 0; i < out.size(); i++) {
		if (borne[i].empty())
			continue;
		F3 middle{ 0, 0, 0 };
		for (const auto &[at, size] : borne[i])
			for (int k = 0; k < 3; k++)
				middle[k] += at[k] / borne[i].size();
		float spread = 0;
		for (const auto &[at, size] : borne[i]) {
			spread = std::max(spread, length(sub(at, middle)) + size);
			out[i].mass += LEAF_MASS * size * size * 0.5f;
		}
		out[i].leaves = middle;
		out[i].leaf_radius = spread;
	}
	// what each carries, from the tips in (a bone always comes after the one it grows from)
	for (size_t i = out.size(); i-- > 0;) {
		const int32_t p = out[i].parent;
		if (p < 0)
			continue;
		out[p].mass += out[i].mass;
		out[p].reach = std::max(out[p].reach, length(sub(out[i].pivot, out[p].pivot)) + out[i].reach);
	}
	return out;
}

Finder::Finder(const Graph &graph) : m_runs(graph.axes.size()), m_stem(graph.leaves.size()), m_own(graph.leaves.size(), -1)
{
	const std::vector<Beam> all = beams(graph);
	for (size_t i = 0; i < all.size(); i++)
		m_runs[all[i].axis].push_back({ all[i].last, (int32_t)i });
	// the leaves large enough to bend on their own, the largest first (a plant's LEAF_BONES at most), on a stem
	std::vector<size_t> large;
	for (size_t i = 0; i < graph.leaves.size(); i++) {
		const Graph::Leaf &l = graph.leaves[i];
		m_stem[i] = at(l.axis, l.point + 1);
		if (m_stem[i] >= 0 && l.size / 65536.f / graph.grain >= LEAF_BONE)
			large.push_back(i);
	}
	std::stable_sort(large.begin(), large.end(), [&](size_t a, size_t b) { return graph.leaves[a].size > graph.leaves[b].size; });
	large.resize(std::min(large.size(), LEAF_BONES));
	std::sort(large.begin(), large.end());
	int32_t next = (int32_t)all.size();
	for (size_t i : large)
		m_own[i] = next++;
}

int32_t Finder::leaf(size_t leaf) const
{
	return m_own[leaf] >= 0 ? m_own[leaf] : m_stem[leaf];
}

// (a point at a beam's joint is the earlier beam's: a branch from there moves with what's below it)
int32_t Finder::at(int32_t axis, int32_t point) const
{
	if (axis < 0 || axis >= (int32_t)m_runs.size() || m_runs[axis].empty())
		return -1;
	for (const auto &[last, index] : m_runs[axis])
		if (point <= last)
			return index;
	return m_runs[axis].back().second;
}

int32_t Finder::tipOf(int32_t axis) const
{
	return axis < 0 || axis >= (int32_t)m_runs.size() || m_runs[axis].empty() ? -1 : m_runs[axis].back().second;
}

} // namespace flora::bones
