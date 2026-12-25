// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/make/place/terra_leaves.h"
#include "src/engine/runtime/state/map/map.h"

namespace terra {

namespace {

constexpr s32 STEPS = shape::STEPS;
constexpr s32 Q = STEPS / flora::CROWN_GRAIN; // sixteenths a cell spans

s32 floorDiv(s32 a, s32 b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
// A cell turned as the plant stands (mirrored, then quarter turns: as terra_flora.cpp's cutOf turns a beam), in
// quarters from its foot node's least corner
v3s16 stood(const flora::CrownCell &c, const sprig::Sprig &pose);

} // namespace

std::map<v3s16, shape::Shape> leafShapes(const flora::Grown &plant, v3s16 foot, const sprig::Sprig &pose)
{
	std::map<v3s16, shape::Shape> out;
	for (const flora::CrownCell &c : plant.leaves) {
		const v3s16 q = stood(c, pose);
		const v3s16 node(floorDiv(q.X, flora::CROWN_GRAIN), floorDiv(q.Y, flora::CROWN_GRAIN), floorDiv(q.Z, flora::CROWN_GRAIN));
		const v3s16 in = q - node * flora::CROWN_GRAIN;
		shape::Shape &s = out[foot + node];
		const u16 row = (u16)(((1u << Q) - 1) << (in.X * Q));
		for (s32 y = in.Y * Q; y < in.Y * Q + Q; y++)
			for (s32 z = in.Z * Q; z < in.Z * Q + Q; z++)
				s.setRow(y, z, s.row(y, z) | row);
	}
	return out;
}

void placeLeaves(const flora::Grown &plant, const flora::Colours &colours, v3s16 foot, const sprig::Sprig &pose, v3s16 lo,
		v3s16 hi, const PlantBlocks &blocks, MMVManip &vm, const Open &open, std::map<v3s16, shape::Shape> &shapes)
{
	if (plant.leaves.empty())
		return;
	const u8 colour = paletteIndex(flora::colourOf(flora::Part::Leaf, colours));
	for (const auto &[at, cells] : leafShapes(plant, foot, pose)) {
		if (at.X < lo.X || at.X > hi.X || at.Y < lo.Y || at.Y > hi.Y || at.Z < lo.Z || at.Z > hi.Z || !vm.m_area.contains(at))
			continue;
		const bool leaves = vm.getNodeNoExNoEmerge(at).getContent() == blocks.leaf;
		if (!leaves && !open(at))
			continue; // (wood, ground, anything else: it keeps its node)
		shape::Shape merged = cells;
		if (leaves) {
			auto had = shapes.find(at);
			if (had == shapes.end())
				continue; // (whole already)
			for (s32 y = 0; y < STEPS; y++)
				for (s32 z = 0; z < STEPS; z++)
					merged.setRow(y, z, merged.row(y, z) | had->second.row(y, z));
		} else {
			vm.setNodeNoEmerge(at, MapNode(blocks.leaf, 0, colour));
		}
		if (merged == shape::Shape::whole())
			shapes.erase(at);
		else
			shapes[at] = merged;
	}
}

namespace {

v3s16 stood(const flora::CrownCell &c, const sprig::Sprig &pose)
{
	s32 x = c.x, z = c.z;
	if (pose.mirror())
		x = -x - 1;
	for (int k = 0; k < pose.turn(); k++) {
		const s32 was = x;
		x = -z - 1;
		z = was;
	}
	// (x and z from the foot node's middle, half a block in; y from its floor, on its rise if it's a whole cell's)
	return v3s16((s16)(x + flora::CROWN_GRAIN / 2), (s16)(c.y + floorDiv(pose.rise(), Q)), (s16)(z + flora::CROWN_GRAIN / 2));
}

} // namespace

} // namespace terra
