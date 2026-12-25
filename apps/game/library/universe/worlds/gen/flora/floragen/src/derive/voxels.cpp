// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/derive/voxels.h"
#include "library/universe/worlds/gen/flora/floragen/src/cover/cover.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/canvas.h"
#include "library/universe/worlds/gen/flora/floragen/src/fruit/fruit.h"
#include "library/universe/worlds/gen/flora/floragen/src/grow/grow.h"

namespace flora {

namespace {

const fix WOOD_FROM = R(45); // a stem this thick (voxels) is drawn round

void stem(Canvas &canvas, bool woody, V at, fix radius);
void flower(Canvas &canvas, const Graph::Flower &form, V at);
void hung(Canvas &canvas, const std::vector<fruit::Cell> &bunch, V at);
void findWoody(Plant &plant);

} // namespace

Plant voxels(const Graph &graph)
{
	Canvas canvas(graph.grain);
	for (const Graph::Axis &axis : graph.axes)
		for (const Graph::Point &p : axis.points)
			stem(canvas, graph.woody, p.at, p.radius);
	// leaves over wood, flowers over all: they're laid last
	for (const Graph::Leaf &l : graph.leaves)
		for (const leaf::Cell &c : leaf::cells(graph.leaf, l.at, l.out, l.size))
			canvas.set(c.at, c.part);
	for (const Graph::Bud &bud : graph.buds)
		flower(canvas, graph.flower, bud.at);
	const std::vector<fruit::Cell> bunch = fruit::cells(graph.fruit, graph.fruit.size / 65536.f, graph.grain);
	for (const Graph::Bud &bud : graph.fruits)
		hung(canvas, bunch, bud.at);
	return canvas.finish();
}

Grown grown(const Traits &traits, uint32_t seed, Parts parts, const Ground &ground)
{
	Grown out;
	if (!traits.lives)
		return out;
	if (traits.cover.on) {
		if (parts == Parts::All)
			out.voxels = cover(traits, seed);
	} else {
		out.graph = graph(traits, seed, ground);
		if (parts == Parts::All)
			out.voxels = voxels(out.graph);
		for (const Beam &b : beams(out.graph)) {
			if (!solid(b, out.graph.grain))
				continue;
			out.wood.push_back(b);
			// (its ends, and its width either way of them)
			for (const V &end : { b.from, b.to }) {
				const fix side = fabsx(end.x) > fabsx(end.z) ? fabsx(end.x) : fabsx(end.z);
				out.reach = std::max(out.reach, floorInt(div(side + b.half * 2, toFix(out.graph.grain))) + 1);
				out.top = std::max(out.top, floorInt(div(end.y + b.half * 2, toFix(out.graph.grain))) + 1);
			}
		}
		out.leaves = crown(out.graph);
		for (const CrownCell &c : out.leaves) {
			// (quarters from its foot node's middle: half a block more to its edge)
			const int32_t side = std::max(c.x < 0 ? -c.x : c.x + 1, c.z < 0 ? -c.z : c.z + 1);
			out.reach = std::max(out.reach, (side + CROWN_GRAIN / 2 + CROWN_GRAIN - 1) / CROWN_GRAIN);
			out.top = std::max(out.top, c.y / CROWN_GRAIN + 1);
		}
	}
	if (parts == Parts::All)
		findWoody(out.voxels);
	return out;
}

namespace {

void stem(Canvas &canvas, bool woody, V at, fix radius)
{
	const Part part = woody ? Part::Wood : Part::Flesh;
	if (radius < WOOD_FROM) {
		// thinner than a voxel: a woody one's a branch as thick as it is; a green one's a voxel of stem
		canvas.set(at, woody ? Part::Branch : Part::Flesh, (uint8_t)std::clamp(roundInt(radius * 32), 3, 16));
		return;
	}
	const int32_t r = floorInt(radius) + 1;
	const int64_t limit = (int64_t)radius * radius;
	const int32_t cx = roundInt(at.x), cy = roundInt(at.y), cz = roundInt(at.z);
	for (int32_t dy = -r; dy <= r; dy++)
		for (int32_t dz = -r; dz <= r; dz++)
			for (int32_t dx = -r; dx <= r; dx++) {
				const V d{ toFix(cx + dx) - at.x, toFix(cy + dy) - at.y, toFix(cz + dz) - at.z };
				if (square(d) <= limit)
					canvas.set(cx + dx, cy + dy, cz + dz, part);
			}
	canvas.set(at, part);
}

// A flower: up its stalk, then a head as wide as the form says (or one voxel of bloom).
void flower(Canvas &canvas, const Graph::Flower &form, V at)
{
	V pos = at;
	for (fix s = 0; s < form.raised; s += ONE) {
		pos = pos + V{ 0, ONE, 0 };
		canvas.set(pos, Part::Flesh);
	}
	const fix r = form.head / 2;
	if (r < R(60)) {
		canvas.set(pos + V{ 0, ONE, 0 }, Part::Flower);
		return;
	}
	const int32_t n = floorInt(r) + 1;
	const int64_t limit = (int64_t)r * r;
	for (int32_t dy = 0; dy <= n; dy++)
		for (int32_t dz = -n; dz <= n; dz++)
			for (int32_t dx = -n; dx <= n; dx++)
				if ((int64_t)toFix(dx) * toFix(dx) + (int64_t)toFix(dz) * toFix(dz) + (int64_t)toFix(dy) * toFix(dy) * 4 <= limit)
					canvas.set(roundInt(pos.x) + dx, roundInt(pos.y) + 1 + dy, roundInt(pos.z) + dz, Part::Flower);
}

// A bunch of fruit (fruit/fruit.h, in the plant's voxels) where it hangs.
void hung(Canvas &canvas, const std::vector<fruit::Cell> &bunch, V at)
{
	for (const fruit::Cell &c : bunch)
		canvas.set(roundInt(at.x) + c.at[0], roundInt(at.y) + c.at[1], roundInt(at.z) + c.at[2], c.part);
}

// Each voxel's woody neighbours (Plant::woody).
void findWoody(Plant &plant)
{
	// (its wood as bits in a box round it, a voxel's margin each way: 26 looks a voxel, no hashing)
	int32_t lo[3] = { INT16_MAX, INT16_MAX, INT16_MAX }, hi[3] = { INT16_MIN, INT16_MIN, INT16_MIN };
	for (const Voxel &v : plant.voxels) {
		const int32_t c[3] = { v.x, v.y, v.z };
		for (int k = 0; k < 3; k++) {
			lo[k] = std::min(lo[k], c[k] - 1);
			hi[k] = std::max(hi[k], c[k] + 1);
		}
	}
	const int32_t nx = hi[0] - lo[0] + 1, ny = hi[1] - lo[1] + 1, nz = hi[2] - lo[2] + 1;
	const auto cellOf = [&](int32_t x, int32_t y, int32_t z) { return ((size_t)(y - lo[1]) * nz + (z - lo[2])) * nx + (x - lo[0]); };
	std::vector<bool> wood(plant.voxels.empty() ? 0 : (size_t)nx * ny * nz);
	for (const Voxel &v : plant.voxels)
		if (info(v.part).tone == Tone::Bark)
			wood[cellOf(v.x, v.y, v.z)] = true;
	plant.woody.resize(plant.voxels.size());
	for (size_t i = 0; i < plant.voxels.size(); i++) {
		const Voxel &v = plant.voxels[i];
		uint32_t mask = 0;
		for (int32_t dy = -1; dy <= 1; dy++)
			for (int32_t dz = -1; dz <= 1; dz++)
				for (int32_t dx = -1; dx <= 1; dx++)
					if ((dx || dy || dz) && wood[cellOf(v.x + dx, v.y + dy, v.z + dz)])
						mask |= 1u << ((dy + 1) * 9 + (dz + 1) * 3 + (dx + 1));
		plant.woody[i] = mask;
	}
}

} // namespace

} // namespace flora
