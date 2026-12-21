// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#include "tests/unit/unit.h"

#include <memory>

#include "src/engine/platform/base/gamedef.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/state/map/voxel/voxel.h"
#include "src/engine/runtime/state/map/dummymap.h"
#include "src/engine/platform/base/printing.h"

////////////////////////////////////////////////////////////////////////////////

TEST_CASE("VoxelManipulator: nodes read back, and nothing outside its area does")
{
	unit::Defs defs;
	const NodeDefManager *nodedef = defs.getNodeDefManager();
	VoxelManipulator v;

	v.print(infostream, nodedef);
	CHECK(v.m_area.hasEmptyExtent());

	infostream << "*** Setting (-1,0,-1) ***" << std::endl;
	v.setNode(v3s16(-1,0,-1), MapNode(defs.content.grass));

	v.print(infostream, nodedef);
	CHECK(v.getNode(v3s16(-1,0,-1)).getContent() == defs.content.grass);

	infostream << "*** Reading from inexistent (0,0,-1) ***" << std::endl;

	CHECK_THROWS_AS(v.getNode(v3s16(0,0,-1)), InvalidPositionException);
	v.print(infostream, nodedef);

	infostream << "*** Adding area ***" << std::endl;

	VoxelArea a(v3s16(-1,-1,-1), v3s16(1,1,1));
	v.addArea(a);
	v.print(infostream, nodedef);

	CHECK(v.getNode(v3s16(-1,0,-1)).getContent() == defs.content.grass);
	CHECK_THROWS_AS(v.getNode(v3s16(0,1,1)), InvalidPositionException);
}

TEST_CASE("VoxelManipulator: emerging reads only what is new, and out of bounds is empty")
{
	unit::Defs defs;
	constexpr int bs = MAP_BLOCKSIZE;

	DummyMap map(&defs, {0,0,0}, {1,1,1});
	map.fill({0,0,0}, {1,1,1}, CONTENT_AIR);

	MMVManip vm(&map);
	CHECK(!vm.isOrphan());

	// emerge something
	vm.initialEmerge({0,0,0}, {0,0,0});
	CHECK(vm.m_area.MinEdge == v3s16(0));
	CHECK(vm.m_area.MaxEdge == v3s16(bs-1));
	CHECK(vm.getNodeNoExNoEmerge({0,0,0}).getContent() == CONTENT_AIR);

	map.setNode({0,   1,0}, defs.content.brick);
	map.setNode({0,bs+1,0}, defs.content.brick);

	// emerge top block: this should not re-read the first one
	vm.initialEmerge({0,0,0}, {0,1,0});
	CHECK(vm.m_area.getExtent() == v3s32(bs,2*bs,bs));

	CHECK(vm.getNodeNoExNoEmerge({0,   1,0}).getContent() == CONTENT_AIR);
	CHECK(vm.getNodeNoExNoEmerge({0,bs+1,0}).getContent() == defs.content.brick);

	// emerge out of bounds: should produce empty data
	vm.initialEmerge({0,2,0}, {0,2,0}, false);
	CHECK(vm.m_area.getExtent() == v3s32(bs,3*bs,bs));

	CHECK(vm.getNodeNoExNoEmerge({0,2*bs,0}).getContent() == CONTENT_IGNORE);
	CHECK(!vm.exists({0,2*bs,0}));

	// clear
	vm.clear();
	CHECK(vm.m_area.hasEmptyExtent());
}

TEST_CASE("VoxelManipulator: blitting back writes what was set, not ignore")
{
	unit::Defs defs;
	DummyMap map(&defs, {-1,-1,-1}, {1,1,1});
	map.fill({0,0,0}, {0,0,0}, CONTENT_AIR);

	std::unique_ptr<MMVManip> vm2;

	{
		MMVManip vm(&map);
		vm.initialEmerge({0,0,0}, {0,0,0});
		CHECK(vm.exists({0,0,0}));
		vm.setNodeNoEmerge({0,0,0}, defs.content.stone);
		vm.setNodeNoEmerge({1,1,1}, defs.content.grass);
		vm.setNodeNoEmerge({2,2,2}, CONTENT_IGNORE);
		// test out clone and reparent too
		vm2.reset(vm.clone());
	}

	CHECK(vm2);
	CHECK(vm2->isOrphan());
	vm2->reparent(&map);

	std::map<v3s16, MapBlock*> modified;
	vm2->blitBackAll(&modified);
	CHECK(modified.size() == 1);
	CHECK(modified.begin()->first == v3s16(0,0,0));

	CHECK(map.getNode({0,0,0}).getContent() == defs.content.stone);
	CHECK(map.getNode({1,1,1}).getContent() == defs.content.grass);
	// ignore nodes are not written (is this an intentional feature?)
	CHECK(map.getNode({2,2,2}).getContent() == CONTENT_AIR);
}

TEST_CASE("VoxelManipulator: blitting back skips blocks that were never initialized")
{
	unit::Defs defs;
	constexpr int bs = MAP_BLOCKSIZE;

	DummyMap map(&defs, {0,0,0}, {1,1,1});
	map.fill({0,0,0}, {1,1,1}, CONTENT_AIR);

	// Create a vmanip "manually" without using initialEmerge
	MMVManip vm(&map);
	vm.addArea(VoxelArea({0,0,0}, v3s16(1,2,1) * bs - v3s16(1)));

	// Lower block is initialized with ignore, upper with lava
	for(s16 z=0; z<bs; z++)
	for(s16 y=0; y<2*bs; y++)
	for(s16 x=0; x<bs; x++) {
		auto c = y >= bs ? defs.content.lava : CONTENT_IGNORE;
		vm.setNodeNoEmerge({x,y,z}, c);
	}
	// But pretend the upper block was not actually initialized
	vm.setFlags(VoxelArea({0,bs,0}, v3s16(1,2,1) * bs - v3s16(1)), VOXELFLAG_NO_DATA);
	// Add a node to the lower one
	vm.setNodeNoEmerge({0,1,0}, defs.content.torch);

	// Verify covered blocks
	{
		auto cov = vm.getCoveredBlocks();
		CHECK(cov.size() == 2);
		auto it = cov.find({0,0,0});
		CHECK((it != cov.end() && it->second));
		it = cov.find({0,1,0});
		CHECK((it != cov.end() && !it->second));
	}

	// Now blit it back
	std::map<v3s16, MapBlock*> modified;
	vm.blitBackAll(&modified);
	// The lower block data should have been written
	CHECK(modified.size() == 1);
	CHECK(modified.begin()->first == v3s16(0,0,0));
	CHECK(map.getNode({0,1,0}).getContent() == defs.content.torch);
	// The upper one should not!
	CHECK(map.getNode({0,bs,0}).getContent() == CONTENT_AIR);
}
