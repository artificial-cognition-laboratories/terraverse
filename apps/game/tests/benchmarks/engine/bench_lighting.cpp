// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2022 Luanti Authors (benchmark_lighting, ported)

#include "tests/benchmarks/perf.h"

#include "src/engine/platform/base/dummygamedef.h"
#include "src/engine/runtime/state/map/dummymap.h"
#include "src/engine/runtime/state/map/voxel/voxelalgorithms.h"

/*
	What the light costs when a block is placed or dug (Luanti's benchmark_lighting, ported): a platform of stone
	over a light shining up at it, in a map of 2 x 2 x 2 map blocks. A torch put down and taken away under it
	(voxalgo update lighting, what a player's place and dig run), and a node changed in a voxel manipulator and
	blitted back with the light worked out (what the generator and a falling block run). A result is per change
	(one place or one dig).
*/
BENCH("lighting: a platform with a light under it")
{
	DummyGameDef gamedef;
	NodeDefManager *ndef = gamedef.getWritableNodeDefManager();

	const v3s16 pmin(-16, -16, -16), pmax(15, 15, 15);
	const v3s16 bpmin = getNodeBlockPos(pmin), bpmax = getNodeBlockPos(pmax);
	DummyMap map(&gamedef, bpmin, bpmax);

	content_t content_wall;
	{
		ContentFeatures f;
		f.name = "stone";
		content_wall = ndef->set(f.name, std::move(f));
	}
	content_t content_light;
	{
		ContentFeatures f;
		f.name = "light";
		f.param_type = CPT_LIGHT;
		f.light_propagates = true;
		f.light_source = 14;
		content_light = ndef->set(f.name, std::move(f));
	}

	// a platform with a light below it
	{
		std::map<v3s16, MapBlock *> modified;
		MMVManip vm(&map);
		vm.initialEmerge(bpmin, bpmax, false);
		const s32 volume = vm.m_area.getVolume();
		for (s32 i = 0; i < volume; i++)
			vm.m_data[i] = MapNode(CONTENT_AIR);
		for (s16 z = -10; z <= 10; z++)
			for (s16 x = -10; x <= 10; x++)
				vm.setNodeNoEmerge(v3s16(x, 1, z), MapNode(content_wall));
		vm.setNodeNoEmerge(v3s16(0, -10, 0), MapNode(content_light));
		voxalgo::blit_back_with_light(&map, &vm, &modified);
	}

	// (the light a torch gives the node beside it: what the work is for)
	const auto lit = [&] {
		const MapNode n = map.getNode(v3s16(1, 0, 0));
		return n.getLight(LIGHTBANK_NIGHT, ndef->getLightingFlags(n));
	};
	std::map<v3s16, MapBlock *> before;
	const u8 dark = lit();
	map.addNodeAndUpdate(v3s16(0, 0, 0), MapNode(content_light), before);
	CHECK(lit() > dark + 5);
	map.removeNodeAndUpdate(v3s16(0, 0, 0), before);
	CHECK(lit() == dark);

	size_t touched = 0;
	perf::measure("lighting.update.torch", [&] {
		std::map<v3s16, MapBlock *> modified;
		map.addNodeAndUpdate(v3s16(0, 0, 0), MapNode(content_light), modified);
		map.removeNodeAndUpdate(v3s16(0, 0, 0), modified);
		touched = modified.size();
		perf::keep(touched);
	}, { .batch = 2, .unit = "change" });

	std::map<v3s16, MapBlock *> modified;
	MMVManip vm(&map);
	vm.initialEmerge(v3s16(0, 0, 0), v3s16(0, 0, 0), false);
	perf::measure("lighting.blit.torch", [&] {
		vm.setNodeNoEmerge(v3s16(0, 0, 0), MapNode(content_light));
		voxalgo::blit_back_with_light(&map, &vm, &modified);
		vm.setNodeNoEmerge(v3s16(0, 0, 0), MapNode(CONTENT_AIR));
		voxalgo::blit_back_with_light(&map, &vm, &modified);
	}, { .batch = 2, .unit = "change" });
	CHECK(!modified.empty());
}
