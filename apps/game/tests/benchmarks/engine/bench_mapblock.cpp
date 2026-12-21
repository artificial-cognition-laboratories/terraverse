// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2023 Luanti Authors (benchmark_mapblock and benchmark_map, ported)

#include "tests/benchmarks/perf.h"

#include "src/engine/platform/base/dummygamedef.h"
#include "src/engine/platform/base/noise.h"
#include "src/engine/platform/base/serialization.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/dummymap.h"
#include <sstream>

/*
	What a map block costs where it's kept and read (Luanti's benchmark_mapblock and benchmark_map, ported): a
	block as the world saves and sends it (serialized in the map's newest format, and read back), and its nodes
	read and written one at a time, in the block itself and through the map across eight of them. Two blocks:
	ground (stone under a surface of grass and sand, a few lit and turned nodes), what most blocks are, and
	noise (every node random), the worst for the compression. A result is per block, or per node.
*/

namespace {

constexpr u8 VERSION = SER_FMT_VER_HIGHEST_WRITE;

struct Content
{
	content_t stone, grass, sand, air = CONTENT_AIR;
};

Content content(DummyGameDef &gamedef)
{
	NodeDefManager *ndef = gamedef.getWritableNodeDefManager();
	Content c;
	for (auto [name, id] : { std::pair<const char *, content_t *>{ "stone", &c.stone }, { "grass", &c.grass }, { "sand", &c.sand } }) {
		ContentFeatures f;
		f.name = name;
		*id = ndef->set(f.name, std::move(f));
	}
	return c;
}

// Ground: a surface a few nodes up and down across the block, stone under and grass or sand on it
void terrain(MapBlock &block, const Content &c)
{
	PcgRandom r(0x9e3779b9);
	for (s16 z = 0; z < MAP_BLOCKSIZE; z++)
		for (s16 x = 0; x < MAP_BLOCKSIZE; x++) {
			const s16 top = 7 + (x * 3 + z * 5) % 4;
			for (s16 y = 0; y < MAP_BLOCKSIZE; y++) {
				const content_t at = y < top ? c.stone : y == top ? ((x + z) % 5 ? c.grass : c.sand) : c.air;
				block.setNodeNoCheck(x, y, z, MapNode(at, at == c.air ? 0 : (u8)(r.next() & 0x7), 0));
			}
		}
}

void scatter(MapBlock &block, const Content &c)
{
	PcgRandom r(0x207366616e3520ULL);
	for (s16 z = 0; z < MAP_BLOCKSIZE; z++)
		for (s16 y = 0; y < MAP_BLOCKSIZE; y++)
			for (s16 x = 0; x < MAP_BLOCKSIZE; x++) {
				const u32 v = r.next();
				block.setNodeNoCheck(x, y, z, MapNode(v % 3 == 0 ? c.stone : v % 3 == 1 ? c.grass : c.sand, (v >> 16) & 0xff, (v >> 24) & 0xff));
			}
}

std::string saved(MapBlock &block)
{
	std::stringstream ss;
	block.serialize(ss, VERSION, true, -1);
	return ss.str();
}

} // namespace

BENCH("mapblock: kept and read, ground and noise")
{
	DummyGameDef gamedef;
	const Content c = content(gamedef);
	for (const bool rough : { false, true }) {
		const std::string name = rough ? "noise" : "ground";
		MapBlock block({}, &gamedef);
		(rough ? scatter : terrain)(block, c);
		const std::string bytes = saved(block);
		REQUIRE(bytes.size() > 100);

		size_t size = 0;
		perf::measure("mapblock.serialize." + name, [&] {
			size = saved(block).size();
			perf::keep(size);
		}, { .unit = "block" });
		CHECK(size == bytes.size());

		MapBlock into({}, &gamedef);
		perf::measure("mapblock.deserialize." + name, [&] {
			std::stringstream in(bytes);
			into.deSerialize(in, VERSION, true);
		}, { .unit = "block" });
		CHECK(into.getNodeNoCheck(3, 3, 3) == block.getNodeNoCheck(3, 3, 3));
	}
}

BENCH("mapblock: nodes read and written")
{
	DummyGameDef gamedef;
	const Content c = content(gamedef);
	MapBlock block({}, &gamedef);
	terrain(block, c);

	constexpr u64 NODES = (u64)MAP_BLOCKSIZE * MAP_BLOCKSIZE * MAP_BLOCKSIZE;
	u32 air = 0;
	perf::measure("mapblock.node.get", [&] {
		air = 0;
		for (s16 z = 0; z < MAP_BLOCKSIZE; z++)
			for (s16 y = 0; y < MAP_BLOCKSIZE; y++)
				for (s16 x = 0; x < MAP_BLOCKSIZE; x++)
					air += block.getNodeNoCheck(x, y, z).getContent() == CONTENT_AIR;
		perf::keep(air);
	}, { .batch = NODES, .unit = "node" });
	CHECK(air > 0);

	perf::measure("mapblock.node.set", [&] {
		for (s16 z = 0; z < MAP_BLOCKSIZE; z++)
			for (s16 y = 0; y < MAP_BLOCKSIZE; y++)
				for (s16 x = 0; x < MAP_BLOCKSIZE; x++)
					block.setNodeNoCheck(x, y, z, MapNode(c.stone, (u8)(x ^ y ^ z), 0));
		perf::keep(block);
	}, { .batch = NODES, .unit = "node" });
	CHECK(block.getNodeNoCheck(5, 5, 5).getContent() == c.stone);

	// through the map: sector, block, node (what a collision or a light reads), across 2 x 2 x 2 blocks
	DummyMap map(&gamedef, v3s16(0, 0, 0), v3s16(1, 1, 1));
	map.fill(v3s16(0, 0, 0), v3s16(1, 1, 1), MapNode(c.stone));
	u32 solid = 0;
	constexpr s16 SIDE = 2 * MAP_BLOCKSIZE;
	perf::measure("mapblock.map.get", [&] {
		solid = 0;
		for (s16 z = 0; z < SIDE; z++)
			for (s16 y = 0; y < SIDE; y++)
				for (s16 x = 0; x < SIDE; x++)
					solid += map.getNode(v3s16(x, y, z)).getContent() == c.stone;
		perf::keep(solid);
	}, { .batch = (u64)SIDE * SIDE * SIDE, .unit = "node" });
	CHECK(solid == (u32)SIDE * SIDE * SIDE);
}
