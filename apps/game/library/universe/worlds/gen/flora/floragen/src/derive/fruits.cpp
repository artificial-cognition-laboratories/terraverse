// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/derive/fruits.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/shell.h"
#include "library/universe/worlds/gen/flora/floragen/src/fruit/fruit.h"
#include <cmath>

namespace flora::mesh::fruits {

namespace {

using Cell = std::array<int32_t, 3>;

// Where a bunch hangs: the grid's cell, how many quarters it's turned, and the bone it rides
struct Hung
{
	Cell base;
	int quarter;
	int32_t bone;
};

std::vector<fruit::Cell> bunchOf(const Graph &graph, int32_t grain);
Hung hungOf(const Graph &graph, const bones::Finder &find, const Graph::Bud &bud, int32_t grain);
Cell turned(Cell c, int quarter);
std::array<float, 3> turned(std::array<float, 3> p, int quarter);
bool there(const Opts &opts, size_t bud);

} // namespace

std::vector<Quad> quads(const Graph &graph, const bones::Finder &find, const Opts &opts)
{
	std::vector<Quad> out;
	if (graph.fruits.empty())
		return out;
	const std::vector<fruit::Cell> bunch = bunchOf(graph, opts.grain);
	// once: its faces, each riding its blush for now (so faces of one blush merge, and no others)
	shell::Cells cells;
	shell::Riding blush;
	for (const fruit::Cell &c : bunch) {
		cells.try_emplace(c.at, c.part);
		blush.try_emplace(c.at, c.blush);
	}
	const float size = 1.f / opts.grain;
	const std::vector<Quad> once = shell::faces({ /*cells*/ cells, /*riding*/ blush, /*size*/ size, /*origin*/ { -0.5f * size, 0, -0.5f * size },
														/*flecked*/ opts.flecked },
			shell::Fill::Inside);
	for (size_t b = 0; b < graph.fruits.size(); b++) {
		if (!there(opts, b))
			continue;
		const Hung h = hungOf(graph, find, graph.fruits[b], opts.grain);
		for (Quad q : once) {
			q.young = (uint8_t)(q.bone * 255 / (fruit::BLUSHES - 1));
			q.bone = h.bone;
			for (auto &corner : q.corner) {
				corner = turned(corner, h.quarter);
				for (int k = 0; k < 3; k++)
					corner[k] += h.base[k] * size;
			}
			q.normal = turned(q.normal, h.quarter);
			out.push_back(q);
		}
	}
	return out;
}

Fitted fitted(const Graph &graph, const bones::Finder &find, const std::vector<int32_t> &grains, size_t most, int32_t flecks_from,
		const std::vector<bool> &picked)
{
	Fitted out{ {}, grains.back() };
	for (const int32_t grain : grains) {
		out = { quads(graph, find, { /*grain*/ grain, /*flecked*/ grain >= flecks_from, /*picked*/ picked }), grain };
		if (out.quads.size() <= most)
			break;
	}
	return out;
}

void lay(const Graph &graph, const bones::Finder &find, const Opts &opts, const Into &into)
{
	if (graph.fruits.empty())
		return;
	const std::vector<fruit::Cell> bunch = bunchOf(graph, opts.grain);
	for (size_t b = 0; b < graph.fruits.size(); b++) {
		if (!there(opts, b))
			continue;
		const Hung h = hungOf(graph, find, graph.fruits[b], opts.grain);
		for (const fruit::Cell &c : bunch) {
			const Cell t = turned(c.at, h.quarter);
			into({ h.base[0] + t[0], h.base[1] + t[1], h.base[2] + t[2] }, c.part, h.bone);
		}
	}
}

std::vector<Box> boxes(const Graph &graph, const bones::Finder &find, int32_t grain)
{
	std::vector<Box> out;
	if (graph.fruits.empty())
		return out;
	const std::vector<fruit::Cell> bunch = bunchOf(graph, grain);
	const float size = 1.f / grain;
	for (const Graph::Bud &bud : graph.fruits) {
		const Hung h = hungOf(graph, find, bud, grain);
		Box box{ { 1e9f, 1e9f, 1e9f }, { -1e9f, -1e9f, -1e9f } };
		for (const fruit::Cell &c : bunch) {
			const Cell t = turned(c.at, h.quarter);
			// (a cell's x and z from its middle, y from its floor: as faces() lays it)
			const float x = (h.base[0] + t[0]) * size, y = (h.base[1] + t[1]) * size, z = (h.base[2] + t[2]) * size;
			const std::array<float, 3> least{ x - 0.5f * size, y, z - 0.5f * size };
			for (int k = 0; k < 3; k++) {
				box.least[k] = std::min(box.least[k], least[k]);
				box.most[k] = std::max(box.most[k], least[k] + size);
			}
		}
		out.push_back(box);
	}
	return out;
}

namespace {

// Its bunch's cells at `grain` to a block (its fruit as wide as it is, fruit::LEAST cells at the least)
std::vector<fruit::Cell> bunchOf(const Graph &graph, int32_t grain)
{
	return fruit::cells(graph.fruit, graph.fruit.size / 65536.f / graph.grain * grain, grain);
}

Hung hungOf(const Graph &graph, const bones::Finder &find, const Graph::Bud &bud, int32_t grain)
{
	const bones::F3 p = bones::place(graph, bud.at);
	const Cell base{ (int32_t)std::floor(p[0] * grain + 0.5f), (int32_t)std::floor(p[1] * grain), (int32_t)std::floor(p[2] * grain + 0.5f) };
	// the way out it hangs: off old wood, out from the stem's middle; at a point or a tip, the way its axis runs there
	const std::vector<Graph::Point> &points = graph.axes[(size_t)bud.axis].points;
	const size_t at = bud.point >= 0 ? (size_t)bud.point : points.size() - 1;
	float x = 0, z = 0;
	if (!points.empty()) {
		const V mid = points[at].at, before = points[at > 0 ? at - 1 : 0].at;
		const bool off = bud.at.x != mid.x || bud.at.z != mid.z;
		x = (off ? bud.at.x - mid.x : mid.x - before.x) / 65536.f;
		z = (off ? bud.at.z - mid.z : mid.z - before.z) / 65536.f;
	}
	const float yaw = x == 0 && z == 0 ? 0 : std::atan2(z, x);
	const int quarter = ((int)std::lround(yaw / 1.5707963f) % 4 + 4) % 4;
	const int32_t bone = bud.point >= 0 ? find.at(bud.axis, bud.point) : find.tipOf(bud.axis);
	return { base, quarter, bone };
}

// A quarter turn about y is (x, z) → (−z, x), as a leaf's yaw turns it (mesh.cpp: shaped)
Cell turned(Cell c, int quarter)
{
	for (int k = 0; k < quarter; k++)
		c = { -c[2], c[1], c[0] };
	return c;
}

std::array<float, 3> turned(std::array<float, 3> p, int quarter)
{
	for (int k = 0; k < quarter; k++)
		p = { -p[2], p[1], p[0] };
	return p;
}

bool there(const Opts &opts, size_t bud)
{
	return bud >= opts.picked.size() || !opts.picked[bud];
}

} // namespace

} // namespace flora::mesh::fruits
