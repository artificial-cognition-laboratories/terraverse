// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "library/universe/form/shape/shape.h"
#include "src/engine/runtime/state/map/dummymap.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/platform/base/noise.h"
#include "src/engine/platform/base/serialization.h"
#include <sstream>

using namespace shape;

namespace {

// A rough shape: about half its sixteenths, in lumps.
Shape rough(int seed)
{
	Shape s = Shape::whole();
	for (s16 x = 0; x < STEPS; x++)
		for (s16 y = 0; y < STEPS; y++)
			for (s16 z = 0; z < STEPS; z++)
				if (noise3d_value(x / 3.f, y / 3.f, z / 3.f, seed) > 0)
					s.set({ x, y, z }, false);
	return s;
}

} // namespace

// Every sixteenth that's filled is in exactly one box; none that's empty is.
TEST_CASE("Shape: boxes are the shape")
{
	const Shape s = rough(3);
	CHECK((!s.empty() && !s.isWhole()));
	std::vector<aabb3f> boxes;
	s.boxes(boxes);
	for (s16 x = 0; x < STEPS; x++)
		for (s16 y = 0; y < STEPS; y++)
			for (s16 z = 0; z < STEPS; z++) {
				const v3f mid = box({ x, y, z }).getCenter();
				int in = 0;
				for (const aabb3f &b : boxes)
					in += b.isPointInside(mid);
				CHECK((int)(in) == (int)(s.has({ x, y, z }) ? 1 : 0));
			}
	// merged, not one a sixteenth
	CHECK(boxes.size() < 1000);
}

// A block's cut nodes survive the disk and the network; a block from
// before (format 29) has none.
TEST_CASE("Shape: kept on disk and sent")
{
	unit::Defs defs;
	IGameDef *gamedef = &defs;
	const Shape s = rough(5);
	for (bool disk : { true, false }) {
		MapBlock block({}, gamedef);
		for (s16 x = 0; x < MAP_BLOCKSIZE; x++)
			for (s16 y = 0; y < MAP_BLOCKSIZE; y++)
				for (s16 z = 0; z < MAP_BLOCKSIZE; z++)
					block.setNodeNoCheck({ x, y, z }, MapNode(CONTENT_AIR));
		block.setNodeNoCheck({ 3, 4, 5 }, MapNode(defs.content.stone));
		block.m_shapes.set({ 3, 4, 5 }, s);

		std::stringstream ss(std::ios::binary | std::ios::in | std::ios::out);
		block.serialize(ss, SER_FMT_VER_HIGHEST_WRITE, disk, -1);
		MapBlock back({}, gamedef);
		back.deSerialize(ss, SER_FMT_VER_HIGHEST_WRITE, disk);
		const Shape *got = back.m_shapes.get({ 3, 4, 5 });
		CHECK((got && *got == s));
		CHECK(!back.m_shapes.get({ 3, 4, 6 }));
	}

	MapBlock block({}, gamedef);
	block.setNodeNoCheck({ 1, 1, 1 }, MapNode(defs.content.stone));
	block.m_shapes.set({ 1, 1, 1 }, s);
	std::stringstream ss(std::ios::binary | std::ios::in | std::ios::out);
	block.serialize(ss, 29, true, -1);
	MapBlock back({}, gamedef);
	back.deSerialize(ss, 29, true);
	CHECK(back.m_shapes.empty());
}

// A shape is its material's: the node becoming something else (set, or
// written through a voxel manipulator) is whole; the same material keeps
// it. A whole shape isn't kept.
TEST_CASE("Shape: goes with its material")
{
	unit::Defs defs;
	IGameDef *gamedef = &defs;
	DummyMap map(gamedef, { 0, 0, 0 }, { 0, 0, 0 });
	map.fill({ 0, 0, 0 }, { 0, 0, 0 }, MapNode(defs.content.stone));
	const v3s16 p(2, 2, 2), q(5, 5, 5);
	const Shape s = rough(7);
	CHECK((map.setShape(p, s) && map.setShape(q, s)));

	map.setNode(p, MapNode(defs.content.stone, 7)); // a param, not the material
	CHECK(map.getShape(p));
	map.setNode(p, MapNode(CONTENT_AIR));
	CHECK(!map.getShape(p));

	MapBlock *block = map.getBlockNoCreate({ 0, 0, 0 });
	VoxelManipulator vm;
	vm.addArea(VoxelArea(v3s16(0), v3s16(MAP_BLOCKSIZE - 1)));
	block->copyTo(vm);
	block->copyFrom(vm);
	CHECK(map.getShape(q)); // nothing changed
	vm.setNodeNoEmerge(q, MapNode(defs.content.grass));
	block->copyFrom(vm);
	CHECK(!map.getShape(q));

	map.setNode(p, MapNode(defs.content.stone));
	CHECK(map.setShape(p, s));
	CHECK(map.setShape(p, Shape::whole()));
	CHECK(!map.getShape(p));
	CHECK(!map.setShape({ 100, 0, 0 }, s)); // its block isn't here
}

// The sixteenth hit is the one inside the face; one across a node's side
// is the next node's.
TEST_CASE("Shape: aim")
{
	const v3s16 node(4, -2, 7);
	// the top face of sixteenth (3, 15, 9): y at the node's top
	const v3f centre = intToFloat(node, BS);
	const v3f point = centre + v3f((3.5f / STEPS - 0.5f) * BS, 0.5f * BS, (9.5f / STEPS - 0.5f) * BS);
	const Sixteenth at_ = hit(node, point, v3s16(0, 1, 0));
	CHECK((at_.node == node && at_.cell == v3s16(3, 15, 9)));
	const Sixteenth up = beside(at_, v3s16(0, 1, 0));
	CHECK((up.node == node + v3s16(0, 1, 0) && up.cell == v3s16(3, 0, 9)));
	const Sixteenth west = beside(Sixteenth{ node, v3s16(0, 4, 4) }, v3s16(-1, 0, 0));
	CHECK((west.node == node - v3s16(1, 0, 0) && west.cell == v3s16(15, 4, 4)));
	// a point past the node's top (smoothed ground rising): the cell above's
	const Sixteenth risen = hit(node, centre + v3f(0, 0.8f * BS, 0), v3s16(0, 1, 0));
	CHECK((risen.node == node + v3s16(0, 1, 0) && risen.cell.Y == 4));
}
