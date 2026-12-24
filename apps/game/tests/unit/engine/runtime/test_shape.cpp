// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "library/universe/form/shape/shape.h"
#include "src/engine/runtime/state/map/dummymap.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/platform/base/noise.h"
#include "src/engine/platform/base/serialization.h"
#include "src/engine/build/define/content/nodemetadata.h"
#include "library/universe/form/cut/cut.h"
#include <memory>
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

// Building at quarters (sprint 202): a block's shapes that are whole quarters are kept in 9 bytes, not 512, and
// what was placed by parts goes with the block; a block saved before (format 36) reads the same, its shapes
// as quarters and its placed things out of its metadata, which is left without them.
TEST_CASE("Shape: quarters and placed things kept with the block, and read from format 36")
{
	unit::Defs defs;
	IGameDef *gamedef = &defs;
	const Shape lower = Shape::ofQuarters(0x00000000FFFFFFFFull);
	const v3s16 pos(2, -1, 3), rel(3, 4, 5);
	const v3s16 node = pos * MAP_BLOCKSIZE + rel;
	const v3s32 at = v3s32(node.X, node.Y, node.Z) * STEPS;
	const record::Member stone{ "core:stone", { at, at + v3s32(15, 7, 15) } };
	const auto block = [&]() {
		auto b = std::make_unique<MapBlock>(pos, gamedef);
		for (s16 x = 0; x < MAP_BLOCKSIZE; x++)
			for (s16 y = 0; y < MAP_BLOCKSIZE; y++)
				for (s16 z = 0; z < MAP_BLOCKSIZE; z++)
					b->setNodeNoCheck({ x, y, z }, MapNode(CONTENT_AIR));
		b->setNodeNoCheck(rel, MapNode(defs.content.stone));
		b->m_shapes.set(rel, lower);
		return b;
	};
	const auto sized = [&](MapBlock &b, u8 version) {
		std::ostringstream os(std::ios::binary);
		b.m_shapes.serialize(os, version); // (the block's shapes as kept, before the block's compressed)
		return os.str().size();
	};

	// now: kept with the block, the shape as quarters
	{
		const auto b = block();
		b->m_placed.set(rel, { stone });
		CHECK(sized(*b, 37) == 2 + 2 + 9);   // (a count, the node, its 9 bytes)
		CHECK(sized(*b, 36) == 2 + 2 + 512); // (before: every sixteenth)
		std::stringstream ss(std::ios::binary | std::ios::in | std::ios::out);
		b->serialize(ss, 37, true, -1);
		MapBlock back(pos, gamedef);
		back.deSerialize(ss, 37, true);
		REQUIRE(back.m_shapes.get(rel));
		CHECK_FALSE(back.m_shapes.get(rel)->finer());
		CHECK(*back.m_shapes.get(rel) == lower);
		REQUIRE(back.m_placed.at(rel).size() == 1);
		CHECK(back.m_placed.at(rel)[0].item == "core:stone");
		CHECK(back.m_placed.at(rel)[0].box.max == stone.box.max);
	}
	// format 36: the record in the node's metadata, as text; read into the block's, the metadata gone with it
	{
		const auto b = block();
		NodeMetadata *meta = new NodeMetadata(gamedef->idef());
		meta->setString(record::KEY, record::write({ stone }));
		b->m_node_metadata.set(rel, meta);
		std::stringstream ss(std::ios::binary | std::ios::in | std::ios::out);
		b->serialize(ss, 36, true, -1);
		MapBlock back(pos, gamedef);
		back.deSerialize(ss, 36, true);
		REQUIRE(back.m_shapes.get(rel));
		CHECK_FALSE(back.m_shapes.get(rel)->finer());
		REQUIRE(back.m_placed.at(rel).size() == 1);
		CHECK(back.m_placed.at(rel)[0].box.min == stone.box.min);
		CHECK_FALSE(back.m_node_metadata.get(rel));
	}
}
