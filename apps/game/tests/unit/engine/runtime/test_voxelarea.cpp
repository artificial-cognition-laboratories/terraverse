// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2018 nerzhul, Loic Blot <loic.blot@unix-experience.fr>

#include "tests/unit/unit.h"
#include "src/engine/runtime/state/map/voxel/voxel.h"

TEST_CASE("VoxelArea: addarea")
{
	VoxelArea v1(v3s16(-1447, -9547, -875), v3s16(-147, 8854, 669));
	VoxelArea v2(v3s16(-887, -8779, -5478), v3s16(447, 4445, 4778));

	v1.addArea(v2);
	CHECK(v1.MinEdge == v3s16(-1447, -9547, -5478));
	CHECK(v1.MaxEdge == v3s16(447, 8854, 4778));
}

TEST_CASE("VoxelArea: pad")
{
	VoxelArea v1(v3s16(-1447, -9547, -875), v3s16(-147, 8854, 669));
	auto old_extent = v1.getExtent();
	v1.pad(v3s16(100, 200, 300));

	CHECK(v1.MinEdge == v3s16(-1547, -9747, -1175));
	CHECK(v1.MaxEdge == v3s16(-47, 9054, 969));
	CHECK(v1.getExtent() > old_extent);
}

TEST_CASE("VoxelArea: extent")
{
	VoxelArea v1(v3s16(-1337, -547, -789), v3s16(-147, 447, 669));
	CHECK(v1.getExtent() == v3s32(1191, 995, 1459));

	VoxelArea v2(v3s16(32493, -32507, 32752), v3s16(32508, -32492, 32767));
	CHECK(v2.getExtent() == v3s32(16, 16, 16));

	// side length bigger than S16_MAX
	VoxelArea v3({-20000, 12, 34}, {20000, 12, 34});
	CHECK(v3.getExtent() == v3s32(40001, 1, 1));

	CHECK(VoxelArea().hasEmptyExtent());
	CHECK(VoxelArea({2,3,4}, {1,2,3}).hasEmptyExtent());
	CHECK(VoxelArea({2,3,4}, {2,2,3}).hasEmptyExtent());
}

TEST_CASE("VoxelArea: volume")
{
	VoxelArea v1(v3s16(-1337, -547, -789), v3s16(-147, 447, 669));
	CHECK((u32)(v1.getVolume()) == (u32)(1728980655));

	VoxelArea v2(v3s16(32493, -32507, 32752), v3s16(32508, -32492, 32767));
	CHECK((u32)(v2.getVolume()) == (u32)(4096));

	// volume bigger than S32_MAX
	VoxelArea v3({1, 1, 1}, {1337, 1337, 1337});
	CHECK((u32)(v3.getVolume()) == (u32)(2389979753U));

	CHECK((u32)(VoxelArea({2,3,4}, {1,2,3}).getVolume()) == (u32)(0));
	CHECK((u32)(VoxelArea({2,3,4}, {2,2,3}).getVolume()) == (u32)(0));
}

TEST_CASE("VoxelArea: contains voxelarea")
{
	VoxelArea v1(v3s16(-1337, -9547, -789), v3s16(-147, 750, 669));
	CHECK((bool)(v1.contains(VoxelArea(v3s16(-200, 10, 10), v3s16(-150, 10, 10)))) == (bool)(true));
	CHECK((bool)(v1.contains(VoxelArea(v3s16(-2550, 10, 10), v3s16(10, 10, 10)))) == (bool)(false));
	CHECK((bool)(v1.contains(VoxelArea(v3s16(-10, 10, 10), v3s16(3500, 10, 10)))) == (bool)(false));
	CHECK((bool)(v1.contains(VoxelArea(
					v3s16(-800, -400, 669), v3s16(-500, 200, 669)))) == (bool)(true));
	CHECK((bool)(v1.contains(VoxelArea(
					v3s16(-800, -400, 670), v3s16(-500, 200, 670)))) == (bool)(false));
}

TEST_CASE("VoxelArea: contains point")
{
	VoxelArea v1(v3s16(-1337, -9547, -789), v3s16(-147, 750, 669));
	CHECK((bool)(v1.contains(v3s16(-200, 10, 10))) == (bool)(true));
	CHECK((bool)(v1.contains(v3s16(-10000, 10, 10))) == (bool)(false));
	CHECK((bool)(v1.contains(v3s16(-100, 10000, 10))) == (bool)(false));
	CHECK((bool)(v1.contains(v3s16(-100, 100, 10000))) == (bool)(false));
	CHECK((bool)(v1.contains(v3s16(-100, 100, -10000))) == (bool)(false));
	CHECK((bool)(v1.contains(v3s16(10000, 100, 10))) == (bool)(false));

	VoxelArea v2;
	CHECK((bool)(v2.contains(v3s16(-200, 10, 10))) == (bool)(false));
	CHECK((bool)(v2.contains(v3s16(0, 0, 0))) == (bool)(false));
	CHECK((bool)(v2.contains(v3s16(1, 1, 1))) == (bool)(false));
	CHECK((bool)(v2.contains(v3s16(-1, -1, -1))) == (bool)(false));
}

TEST_CASE("VoxelArea: contains i")
{
	VoxelArea v1(v3s16(-1337, -9547, -789), v3s16(-147, 750, 669));
	CHECK((bool)(v1.contains(10)) == (bool)(true));
	CHECK((bool)(v1.contains(v1.getVolume())) == (bool)(false));
	CHECK((bool)(v1.contains(v1.getVolume() - 1)) == (bool)(true));
	CHECK((bool)(v1.contains(v1.getVolume() + 1)) == (bool)(false));
	CHECK((bool)(v1.contains(-1)) == (bool)(false));

	VoxelArea v2(v3s16(10, 10, 10), v3s16(30, 30, 30));
	CHECK((bool)(v2.contains(10)) == (bool)(true));
	CHECK((bool)(v2.contains(0)) == (bool)(true));
	CHECK((bool)(v2.contains(-1)) == (bool)(false));

	VoxelArea v3;
	CHECK((bool)(v3.contains(0)) == (bool)(false));
	CHECK((bool)(v3.contains(-1)) == (bool)(false));
	CHECK((bool)(v3.contains(1)) == (bool)(false));
	CHECK((bool)(v3.contains(2)) == (bool)(false));
}

TEST_CASE("VoxelArea: equal")
{
	VoxelArea v1(v3s16(-1337, -9547, -789), v3s16(-147, 750, 669));
	CHECK((bool)(v1 == VoxelArea(v3s16(-1337, -9547, -789), v3s16(-147, 750, 669))) == (bool)(true));
	CHECK((bool)(v1 == VoxelArea(v3s16(-147, 0, 0), v3s16(0, 750, 669))) == (bool)(false));
	CHECK((bool)(v1 == VoxelArea(v3s16(0, 0, 0), v3s16(0, 0, 0))) == (bool)(false));
}

TEST_CASE("VoxelArea: plus")
{
	VoxelArea v1(v3s16(-10, -10, -10), v3s16(100, 100, 100));
	CHECK(v1 + v3s16(10, 0, 0) ==
			VoxelArea(v3s16(0, -10, -10), v3s16(110, 100, 100)));
	CHECK(v1 + v3s16(10, -10, 0) ==
			VoxelArea(v3s16(0, -20, -10), v3s16(110, 90, 100)));
	CHECK(v1 + v3s16(0, 0, 35) ==
			VoxelArea(v3s16(-10, -10, 25), v3s16(100, 100, 135)));
}

TEST_CASE("VoxelArea: minor")
{
	VoxelArea v1(v3s16(-10, -10, -10), v3s16(100, 100, 100));
	CHECK(v1 - v3s16(10, 0, 0) ==
			VoxelArea(v3s16(-20, -10, -10), v3s16(90, 100, 100)));
	CHECK(v1 - v3s16(10, -10, 0) ==
			VoxelArea(v3s16(-20, 0, -10), v3s16(90, 110, 100)));
	CHECK(v1 - v3s16(0, 0, 35) ==
			VoxelArea(v3s16(-10, -10, -45), v3s16(100, 100, 65)));
}

TEST_CASE("VoxelArea: diff")
{
	const VoxelArea v1({-10, -10, -10}, {100, 100, 100});
	std::vector<VoxelArea> res;

	v1.diff(VoxelArea({-10, -10, -10}, {99, 100, 100}), res);
	CHECK(res.size() == 1U);
	CHECK(res[0] == VoxelArea({100, -10, -10}, {100, 100, 100}));
	res.clear();

	v1.diff(VoxelArea({-10, -10, -10}, {100, 50, 80}), res);
	CHECK(res.size() == 2U);
	CHECK(res[0] == VoxelArea({-10, -10, 81}, {100, 100, 100}));
	CHECK(res[1] == VoxelArea({-10, 51, -10}, {100, 100, 80}));
	res.clear();

	// edge cases
	v1.diff(v1, res);
	CHECK(res.empty());
	v1.diff(VoxelArea(), res);
	CHECK(res.size() == 1U);
	CHECK(res[0] == v1);
}

TEST_CASE("VoxelArea: intersect")
{
	VoxelArea v1({-10, -10, -10}, {10, 10, 10});
	VoxelArea v2({1, 2, 3}, {4, 5, 6});
	VoxelArea v3({11, 11, 11}, {11, 11, 11});
	VoxelArea v4({-11, -2, -10}, {10, 2, 11});
	CHECK(v2.intersect(v1) == v2);
	CHECK(!v2.intersect(v1).hasEmptyExtent());
	CHECK(v1.intersect(v2) == v2.intersect(v1));
	CHECK(v1.intersect(v3).hasEmptyExtent());
	CHECK(v3.intersect(v1) == v1.intersect(v3));
	CHECK(v1.intersect(v4) ==
			VoxelArea({-10, -2, -10}, {10, 2, 10}));

	// edge cases
	CHECK(VoxelArea().intersect(v1).hasEmptyExtent());
	CHECK(v1.intersect(VoxelArea()).hasEmptyExtent());
}

TEST_CASE("VoxelArea: index xyz all pos")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(156, 25, 236)) == (s32)(155));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(156, 25, 236)) == (s32)(1310722495));
}

TEST_CASE("VoxelArea: index xyz x neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(-147, 25, 366)) == (s32)(-148));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(-147, 25, 366)) == (s32)(-821642064));
}

TEST_CASE("VoxelArea: index xyz y neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(247, -269, 100)) == (s32)(246));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(247, -269, 100)) == (s32)(-951958678));
}

TEST_CASE("VoxelArea: index xyz z neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(244, 336, -887)) == (s32)(243));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(244, 336, -887)) == (s32)(-190690273));
}

TEST_CASE("VoxelArea: index xyz xy neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(-365, -47, 6978)) == (s32)(-366));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(-365, -47, 6978)) == (s32)(1797427926));
}

TEST_CASE("VoxelArea: index xyz yz neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(66, -58, -789)) == (s32)(65));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(66, -58, -789)) == (s32)(1439223357));
}

TEST_CASE("VoxelArea: index xyz xz neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(-36, 589, -992)) == (s32)(-37));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(-36, 589, -992)) == (s32)(-1937179681));
}

TEST_CASE("VoxelArea: index xyz all neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(-88, -99, -1474)) == (s32)(-89));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(-88, -99, -1474)) == (s32)(-1366133749));
}

TEST_CASE("VoxelArea: index v3s16 all pos")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(v3s16(156, 25, 236))) == (s32)(155));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(v3s16(156, 25, 236))) == (s32)(1310722495));
}

TEST_CASE("VoxelArea: index v3s16 x neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(v3s16(-147, 25, 366))) == (s32)(-148));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(v3s16(-147, 25, 366))) == (s32)(-821642064));
}

TEST_CASE("VoxelArea: index v3s16 y neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(v3s16(247, -269, 100))) == (s32)(246));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(v3s16(247, -269, 100))) == (s32)(-951958678));
}

TEST_CASE("VoxelArea: index v3s16 z neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(v3s16(244, 336, -887))) == (s32)(243));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(v3s16(244, 336, -887))) == (s32)(-190690273));
}

TEST_CASE("VoxelArea: index v3s16 xy neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(v3s16(-365, -47, 6978))) == (s32)(-366));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(v3s16(-365, -47, 6978))) == (s32)(1797427926));
}

TEST_CASE("VoxelArea: index v3s16 yz neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(v3s16(66, -58, -789))) == (s32)(65));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(v3s16(66, -58, -789))) == (s32)(1439223357));
}

TEST_CASE("VoxelArea: index v3s16 xz neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(v3s16(-36, 589, -992))) == (s32)(-37));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(v3s16(-36, 589, -992))) == (s32)(-1937179681));
}

TEST_CASE("VoxelArea: index v3s16 all neg")
{
	VoxelArea v1;
	CHECK((s32)(v1.index(v3s16(-88, -99, -1474))) == (s32)(-89));

	VoxelArea v2(v3s16(-147, -9547, -875), v3s16(756, 8854, 669));
	CHECK((s32)(v2.index(v3s16(-88, -99, -1474))) == (s32)(-1366133749));
}

TEST_CASE("VoxelArea: add x")
{
	v3s32 extent;
	u32 i = 4;
	VoxelArea::add_x(extent, i, 8);
	CHECK((u32)(i) == (u32)(12));
}

TEST_CASE("VoxelArea: add y")
{
	v3s32 extent(740, 16, 87);
	u32 i = 8;
	VoxelArea::add_y(extent, i, 88);
	CHECK((u32)(i) == (u32)(65128));
}

TEST_CASE("VoxelArea: add z")
{
	v3s32 extent(114, 80, 256);
	u32 i = 4;
	VoxelArea::add_z(extent, i, 8);
	CHECK((u32)(i) == (u32)(72964));
}

TEST_CASE("VoxelArea: add p")
{
	v3s32 extent(33, 14, 742);
	v3s16 a(15, 12, 369);
	u32 i = 4;
	VoxelArea::add_p(extent, i, a);
	CHECK((u32)(i) == (u32)(170893));
}
