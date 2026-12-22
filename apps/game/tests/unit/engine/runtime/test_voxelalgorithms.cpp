// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#include "tests/unit/unit.h"

#include "src/engine/platform/base/gamedef.h"
#include "src/engine/runtime/state/map/voxel/voxelalgorithms.h"
#include "src/engine/platform/util/math/numeric.h"
#include "src/engine/runtime/state/map/dummymap.h"
#include "src/engine/build/define/content/nodedef.h"
#include "library/universe/form/shape/shape.h"

TEST_CASE("VoxelAlgorithms: a voxel line walks neighbours from start to end")
{
	// Test some lines
	std::vector<core::line3d<f32>> lines;
	for (f32 x = -9.1f; x < 9.0f; x += 3.124f)
	for (f32 y = -9.2f; y < 9.0f; y += 3.123f)
	for (f32 z = -9.3f; z < 9.0f; z += 3.122f) {
		lines.emplace_back(-x, -y, -z, x, y, z);
	}
	for (f32 x = -3.0f; x < 3.1f; x += 0.5f)
	for (f32 y = -3.0f; y < 3.1f; y += 0.5f)
	for (f32 z = -3.0f; z < 3.1f; z += 0.5f) {
		lines.emplace_back(-x, -y, -z, x, y, z);
	}
	lines.emplace_back(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	// Test every line
	for (auto l : lines) {
		// Initialize test
		voxalgo::VoxelLineIterator iterator(l.start, l.getVector());

		//Test the first voxel
		v3s16 start_voxel = floatToInt(l.start, 1.0f);
		CHECK(iterator.m_current_node_pos == start_voxel);

		// Values for testing
		v3s16 end_voxel = floatToInt(l.end, 1.0f);
		v3s16 voxel_vector = end_voxel - start_voxel;
		int nodecount = abs(voxel_vector.X) + abs(voxel_vector.Y)
			+ abs(voxel_vector.Z);
		int actual_nodecount = 0;
		v3s16 old_voxel = iterator.m_current_node_pos;

		while (iterator.hasNext()) {
			iterator.next();
			actual_nodecount++;
			v3s16 new_voxel = iterator.m_current_node_pos;
			// This must be a neighbor of the old voxel
			CHECK((f32)((new_voxel - old_voxel).getLengthSQ()) == (f32)(1));
			// The line must intersect with the voxel
			v3f voxel_center = intToFloat(iterator.m_current_node_pos, 1);
			constexpr f32 eps = 1.0e-5f;
			aabb3f box(voxel_center - v3f(0.5f + eps),
				voxel_center + v3f(0.5f + eps));
			CHECK(box.intersectsWithLine(l));
			// Update old voxel
			old_voxel = new_voxel;
		}

		// Test last node
		CHECK(iterator.m_current_node_pos == end_voxel);
		// Test node count
		CHECK((int)(actual_nodecount) == (int)(nodecount));
	}
}

TEST_CASE("VoxelAlgorithms: light spreads from a torch and daylight through a hole")
{
	unit::Defs defs;
	IGameDef *gamedef = &defs;
	v3s16 pmin(-32, -32, -32);
	v3s16 pmax(31, 31, 31);
	v3s16 bpmin = getNodeBlockPos(pmin), bpmax = getNodeBlockPos(pmax);
	DummyMap map(gamedef, bpmin, bpmax);

	// Make a 21x21x21 hollow box centered at the origin.
	{
		std::map<v3s16, MapBlock*> modified_blocks;
		MMVManip vm(&map);
		vm.initialEmerge(bpmin, bpmax, false);
		u32 volume = vm.m_area.getVolume();
		for (u32 i = 0; i < volume; i++)
			vm.m_data[i] = MapNode(CONTENT_AIR);
		for (s16 z = -10; z <= 10; z++)
		for (s16 y = -10; y <= 10; y++)
		for (s16 x = -10; x <= 10; x++)
			vm.setNodeNoEmerge(v3s16(x, y, z), MapNode(defs.content.stone));
		for (s16 z = -9; z <= 9; z++)
		for (s16 y = -9; y <= 9; y++)
		for (s16 x = -9; x <= 9; x++)
			vm.setNodeNoEmerge(v3s16(x, y, z), MapNode(CONTENT_AIR));
		voxalgo::blit_back_with_light(&map, &vm, &modified_blocks);
	}

	// Place two holes on the edges a torch in the center.
	{
		std::map<v3s16, MapBlock*> modified_blocks;
		map.addNodeAndUpdate(v3s16(-10, 0, 0), MapNode(CONTENT_AIR), modified_blocks);
		map.addNodeAndUpdate(v3s16(9, 10, -9), MapNode(defs.content.water), modified_blocks);
		map.addNodeAndUpdate(v3s16(0, 0, 0), MapNode(defs.content.torch), modified_blocks);
		map.addNodeAndUpdate(v3s16(-10, 1, 0), MapNode(defs.content.stone, 153), modified_blocks);
	}

	const NodeDefManager *ndef = gamedef->ndef();
	{
		MapNode n = map.getNode(v3s16(9, 9, -9));
		CHECK((int)(n.getLight(LIGHTBANK_NIGHT, ndef->getLightingFlags(n))) == (int)(0));
		CHECK((int)(n.getLight(LIGHTBANK_DAY, ndef->getLightingFlags(n))) == (int)(13));
	}
	{
		MapNode n = map.getNode(v3s16(0, 1, 0));
		CHECK((int)(n.getLight(LIGHTBANK_NIGHT, ndef->getLightingFlags(n))) == (int)(12));
		CHECK((int)(n.getLight(LIGHTBANK_DAY, ndef->getLightingFlags(n))) == (int)(12));
	}
	{
		MapNode n = map.getNode(v3s16(-9, -1, 0));
		CHECK((int)(n.getLight(LIGHTBANK_NIGHT, ndef->getLightingFlags(n))) == (int)(3));
		CHECK((int)(n.getLight(LIGHTBANK_DAY, ndef->getLightingFlags(n))) == (int)(12));
	}
	{
		MapNode n = map.getNode(v3s16(-10, 0, 0));
		CHECK((int)(n.getLight(LIGHTBANK_NIGHT, ndef->getLightingFlags(n))) == (int)(3));
		CHECK((int)(n.getLight(LIGHTBANK_DAY, ndef->getLightingFlags(n))) == (int)(14));
	}
	{
		MapNode n = map.getNode(v3s16(-11, 0, 0));
		CHECK((int)(n.getLight(LIGHTBANK_NIGHT, ndef->getLightingFlags(n))) == (int)(2));
		CHECK((int)(n.getLight(LIGHTBANK_DAY, ndef->getLightingFlags(n))) == (int)(15));
	}
	{
		// Test that irrelevant param1 values are not clobbered.
		MapNode n = map.getNode(v3s16(-10, 1, 0));
		CHECK((int)(n.getParam1()) == (int)(153));
	}
}

// Map::setNodes (sprint 190: a structure pasted, an area filled) leaves the map as setting each of its nodes one
// at a time does: the same nodes, the same light in both banks, what lay on a changed node cleared; a place it's
// given nothing for is left as it is.
TEST_CASE("VoxelAlgorithms: many nodes set at once are lit as one by one")
{
	unit::Defs defs;
	IGameDef *gamedef = &defs;
	const v3s16 pmin(-32, -32, -32), pmax(31, 31, 31);
	const v3s16 bpmin = getNodeBlockPos(pmin), bpmax = getNodeBlockPos(pmax);
	const auto box = [&](DummyMap &map) {
		std::map<v3s16, MapBlock *> modified;
		MMVManip vm(&map);
		vm.initialEmerge(bpmin, bpmax, false);
		for (u32 i = 0; i < vm.m_area.getVolume(); i++)
			vm.m_data[i] = MapNode(CONTENT_AIR);
		for (s16 z = -10; z <= 10; z++)
			for (s16 y = -10; y <= 10; y++)
				for (s16 x = -10; x <= 10; x++)
					vm.setNodeNoEmerge(v3s16(x, y, z), MapNode((std::abs(x) == 10 || std::abs(y) == 10 || std::abs(z) == 10) ? defs.content.stone : CONTENT_AIR));
		voxalgo::blit_back_with_light(&map, &vm, &modified);
	};
	DummyMap one(gamedef, bpmin, bpmax), many(gamedef, bpmin, bpmax);
	box(one);
	box(many);
	// a sculpted stone in the wall, on both (a corner cut off it): the window cut through it takes it away
	shape::Shape cut = shape::Shape::whole();
	cut.set({ 0, 0, 0 }, false);
	CHECK(one.setShape(v3s16(-10, 2, 1), cut));
	CHECK(many.setShape(v3s16(-10, 2, 1), cut));
	// a window through the west wall, a torch on a pillar inside, a stone column, and the rest left alone
	const auto at = [&](v3s16 p) -> std::optional<MapNode> {
		if (p.X == -10 && p.Y >= 1 && p.Y <= 3 && p.Z >= -1 && p.Z <= 1)
			return MapNode(CONTENT_AIR);
		if (p == v3s16(0, 0, 0))
			return MapNode(defs.content.torch);
		if (p.X == 4 && p.Z == 4 && p.Y >= -9 && p.Y <= 9)
			return MapNode(defs.content.stone);
		return std::nullopt;
	};
	const v3s16 lo(-10, -10, -10), hi(10, 10, 10);
	{
		std::map<v3s16, MapBlock *> modified;
		for (s16 z = lo.Z; z <= hi.Z; z++)
			for (s16 y = lo.Y; y <= hi.Y; y++)
				for (s16 x = lo.X; x <= hi.X; x++)
					if (const std::optional<MapNode> n = at(v3s16(x, y, z)))
						one.addNodeAndUpdate(v3s16(x, y, z), *n, modified);
	}
	std::map<v3s16, MapBlock *> modified;
	many.setNodes(lo, hi, at, modified);
	CHECK(!modified.empty());
	int differ = 0;
	for (s16 z = pmin.Z; z <= pmax.Z; z++)
		for (s16 y = pmin.Y; y <= pmax.Y; y++)
			for (s16 x = pmin.X; x <= pmax.X; x++) {
				const MapNode a = one.getNode(v3s16(x, y, z)), b = many.getNode(v3s16(x, y, z));
				if (a.getContent() != b.getContent() || a.getParam1() != b.getParam1() || a.getParam2() != b.getParam2())
					differ++;
			}
	CHECK(differ == 0);
	CHECK(!many.getShape(v3s16(-10, 2, 1)));
	CHECK(many.getNode(v3s16(-10, 2, 0)).getContent() == CONTENT_AIR);
	CHECK(many.getNode(v3s16(4, 0, 4)).getContent() == defs.content.stone);
	// the torch lights the room in both
	const NodeDefManager *ndef = gamedef->ndef();
	const MapNode lit = many.getNode(v3s16(0, 1, 0));
	CHECK(lit.getLight(LIGHTBANK_NIGHT, ndef->getLightingFlags(lit)) > 0);
}
