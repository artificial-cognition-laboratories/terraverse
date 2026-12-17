// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What streams.cpp and streams_grow.cpp share: the tuning, the branches and
// how they're kept. Not a door: only Streams includes it.
#pragma once

#include "library/universe/worlds/gen/terra/terragen/src/land/streams/streams.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/memory.h"
#include <algorithm>
#include <array>
#include <future>
#include <mutex>
#include <unordered_map>

namespace terragen {
namespace streams {

// The finest level's lattice: under it a hillside's too short to be cut by
// its own stream (FINEST_M metres, and never under FINEST blocks); finer
// than that, the amplifier's gullies
constexpr int64_t FINEST = 40, FINEST_M = 200;
constexpr int MOST_LEVELS = 12;
// A valley's depth at a level: RELIEF · k_s · cell · (L / half a cell)^FALL,
// as stream power at its balance cuts (k_s the grid's channel steepness)
constexpr fix RELIEF = ratio(5, 10), FALL = ratio(35, 100);
// Its sides: never steeper than a hillside stands, at least VALLEY of its
// lattice wide each side, at most the lattice (what a column looks through)
constexpr fix CRITICAL = ratio(55, 100), VALLEY = ratio(1, 8);
// The grid's surface is a cell's mean: its trunk's floor a cell's valley
// depth under it (Streams::floor), its ridges up to UP of that over it
constexpr fix UP = ONE;
// What a channel drains (cells of average rain) for it to carry water
constexpr fix WET = ratio(15, 10000);
// …and past level THIN_FROM, only some do: a stream's count grows 4× a level
// (what's seen of them 2×), so each level finer keeps KEEP of the last's
// chance, raised by how much more than WET it drains, to the power WETTER (a
// wet hollow's stream runs where a dry hill's doesn't). Fewer small streams,
// every big one
constexpr int THIN_FROM = 2;
constexpr fix KEEP = ratio(1, 2), WETTER = ratio(1, 4);
// Ground this cold the year round (a cell's mean, ~−11 °C: where it's Snow)
// is under ice: no stream runs on it
constexpr fix ICE = -ratio(60, 100);
// A channel in its valley's floor: its water FREEBOARD of its width under the
// floor (at least a half block, at most two), its bed DEEP of its width under
// that (at least a block), and banks sloping from the water's edge up to the
// floor over BANKS of its width (at least two blocks)
constexpr fix FREEBOARD = ratio(1, 12), DEEP = ratio(1, 6), BANKS = ratio(1, 2);
inline int64_t bankOf(int64_t width) { return std::max<int64_t>(mulShift(width, BANKS, FRAC), 2 * ONE); }
// A node's edge to what it drains to, in pieces
constexpr int EDGE_PIECES = 8;
// how many nodes up a node's water is gathered from (sprint 141: a region's reads bounded)
constexpr int AREA_REACH = 6;
// A node's edge leaves along, and arrives along, TANGENT of its length in the
// way the water goes (so edges run on through nodes without a kink)
constexpr fix TANGENT = ratio(1, 2);
// It joins a coarser channel this much of its distance downstream of the
// nearest point (a tributary meets its trunk at about 60°, not square)
constexpr fix ADVANCE = ratio(6, 10);
// A grid run's line, in pieces; a drawn river's, at least this many a meander loop
constexpr int RUN_PIECES = 12, DRAWN_PIECES = 8;
// A drawn river free of the hills: its valley's floor this many of its widths
// either side of it (its meanders' floodplain)
constexpr fix FLOODPLAIN = ratio(15, 10);
// how far a run that isn't a drawn river swings across its line, of its length
constexpr fix BEND = ratio(18, 100);
constexpr int SUB = 8; // fractional bits of a position in blocks
// A level's passes are built TILE³ cubes at once; each keeps up to TILES_KEPT
// tiles (the least recently asked for half dropped past it), and a thread holds
// its last TILE_SLOTS of each
constexpr int64_t TILE = 2;
constexpr size_t TILES_KEPT = 4096, TILE_SLOTS = 256;
// The index of which branches pass a cube is filed a block of BLOCK³ cubes at
// once (the branches whose nodes are within HALO cubes of it), and built a
// region of REGION³ blocks at once; a level keeps up to REGIONS_KEPT of them,
// the least recently asked for dropped first, and a thread holds its last
// READER_SLOTS of each level (a read's 3³ cubes span at most 8 regions)
constexpr int64_t BLOCK = 4, HALO = 2, REGION = 2;
constexpr size_t REGIONS_KEPT = 128, READER_SLOTS = 8;
// The coarse levels (under COARSE_LEVELS: valleys hundreds of blocks wide)
// read off a lattice COARSE_STEP blocks apart, the finer cut exactly
constexpr int COARSE_LEVELS = 3;
constexpr int64_t COARSE_STEP = 8;
// A far tile carves only levels at least this many of its cells across
constexpr int64_t FAR_TILES = 4;

inline uint64_t mix(uint64_t v)
{
	v ^= v >> 30;
	v *= 0xbf58476d1ce4e5b9ull;
	v ^= v >> 27;
	v *= 0x94d049bb133111ebull;
	v ^= v >> 31;
	return v;
}
inline int64_t floorDiv(int64_t a, int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
inline uint64_t keyOf(int64_t i, int64_t j, int64_t l)
{
	return ((uint64_t)(i + (1 << 20)) & 0x1fffff) | ((uint64_t)(j + (1 << 20)) & 0x1fffff) << 21 | ((uint64_t)(l + (1 << 20)) & 0x1fffff) << 42;
}

using V = Streams::V;

struct Near
{
	int64_t d = INT64_MAX, bed = 0, width = 0; // blocks, fixed
	V q{ 0, 0, 0 };
	const Streams::Branch *b = nullptr;
	size_t seg = 0; // q's piece of b, and how far along it
	fix t = 0;
	Streams::Held held; // (what keeps b while it's read)
};

} // namespace streams

struct Streams::Branch
{
	std::vector<V> pts;
	std::vector<int64_t> bed, width; // blocks, fixed; width 0: a dry valley
	int level = 0;
	bool drawn = false; // a grid river ground() draws itself
	V lo{ 0, 0, 0 }, hi{ 0, 0, 0 }; // its box (bounds())
	int64_t widest = 0;             // blocks, fixed
	int64_t lowest = 0;             // its lowest bed, blocks, fixed
	void bounds()
	{
		lowest = *std::min_element(bed.begin(), bed.end());
		lo = hi = pts.front();
		for (const V &p : pts) {
			lo = { std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z) };
			hi = { std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z) };
		}
		widest = width.empty() ? 0 : *std::max_element(width.begin(), width.end());
	}
	// how far p is from its box at least (SUB bits, squared)
	int64_t outside(const V &p) const
	{
		const int64_t dx = std::max({ lo.x - p.x, p.x - hi.x, (int64_t)0 }), dy = std::max({ lo.y - p.y, p.y - hi.y, (int64_t)0 }),
					  dz = std::max({ lo.z - p.z, p.z - hi.z, (int64_t)0 });
		return dx * dx + dy * dy + dz * dz;
	}
	// whether any of it could be within `reach` (blocks, fixed) of p
	bool within(const V &p, int64_t reach) const
	{
		const int64_t r = (reach >> (FRAC - streams::SUB)) + 1;
		return p.x >= lo.x - r && p.x <= hi.x + r && p.y >= lo.y - r && p.y <= hi.y + r && p.z >= lo.z - r && p.z <= hi.z + r;
	}
};

// A level's node: a cube's hashed point, if it lies on land, and the land
// there as the coarser levels left it
struct Streams::Node
{
	bool real = false;
	V p{ 0, 0, 0 };
	int64_t height = 0; // blocks, fixed
};

// Where a node drains: a neighbour (down: its cube), a coarser channel, or nowhere
struct Streams::Choice
{
	bool real = false, down = false;
	int64_t a = 0, b = 0, c = 0;
};

// A pass's tile: one of these filled, a result per cube (indexOf: l fastest)
struct Streams::Tile
{
	std::vector<Node> nodes;
	std::vector<Choice> choices;
	std::vector<int64_t> areas;
	std::vector<std::shared_ptr<const Branch>> edges;
};

struct Streams::Region
{
	std::unordered_map<uint64_t, std::vector<const Branch *>> cubes; // in each, by its node's i, j, l
	std::vector<std::shared_ptr<const Branch>> keep;                 // what they point to
	size_t bytes = 0; // what it holds, as counted() said (memory.h)

	Region() = default;
	Region(const Region &) = delete;
	Region &operator=(const Region &) = delete;
	~Region() { memory::held(memory::Owner::RiverRegions, -(int64_t)bytes, bytes ? -1 : 0); }
	// finished: what it holds worked out and said (a branch two regions share counted in each)
	void counted()
	{
		bytes = sizeof(Region);
		for (const auto &[key, in] : cubes)
			bytes += sizeof(key) + sizeof(in) + in.capacity() * sizeof(const Branch *) + 2 * sizeof(void *);
		for (const std::shared_ptr<const Branch> &b : keep)
			bytes += sizeof(Branch) + 2 * sizeof(void *) + b->pts.capacity() * sizeof(V) + (b->bed.capacity() + b->width.capacity()) * sizeof(int64_t);
		memory::held(memory::Owner::RiverRegions, (int64_t)bytes, 1);
	}
};

// A page of the coarse lattice (sprint 151): PAGE² of its nodes on one face, each the land the coarse levels left
// there (Coarse) and the surface it was cut from; made whole by one thread, kept, never changed
struct Streams::Page
{
	static constexpr int64_t PAGE = 64;
	struct Node
	{
		int64_t top = 0;
		Coarse c;
	};
	int64_t i0 = 0, j0 = 0, w = 0, h = 0; // its first node's, and how many across and down
	std::vector<Node> nodes;               // j fastest
	size_t bytes = 0;

	Page() = default;
	Page(const Page &) = delete;
	Page &operator=(const Page &) = delete;
	~Page() { memory::held(memory::Owner::RiverLattice, -(int64_t)bytes, bytes ? -1 : 0); }
	const Node &at(int64_t i, int64_t j) const { return nodes[(size_t)((i - i0) * h + (j - j0))]; }
	void counted()
	{
		bytes = sizeof(Page) + nodes.capacity() * sizeof(Node);
		memory::held(memory::Owner::RiverLattice, (int64_t)bytes, 1);
	}
};

struct Streams::Kept
{
	// each level's regions: one builder each (the rest wait on its future)
	struct Regions
	{
		std::mutex lock;
		struct Entry
		{
			std::shared_future<std::shared_ptr<const Region>> built;
			uint64_t asked; // when last asked for (the level's tick)
		};
		std::unordered_map<uint64_t, Entry> built;
		uint64_t tick = 0;
	};
	std::array<Regions, streams::MOST_LEVELS + 1> regions;
	// each level's passes' tiles: one builder each (the rest wait on its future)
	struct Tiles
	{
		std::mutex lock;
		struct Entry
		{
			std::shared_future<std::shared_ptr<const Tile>> built;
			uint64_t asked;
		};
		std::unordered_map<uint64_t, Entry> built;
		uint64_t tick = 0;
	};
	std::array<std::array<Tiles, (size_t)Pass::Count>, streams::MOST_LEVELS + 1> tiles;
	std::vector<std::shared_ptr<const Branch>> runs;
	std::unique_ptr<std::once_flag[]> ran;
	// each cell's runs near enough to cut the land round it
	std::vector<std::vector<const Branch *>> rings;
	std::unique_ptr<std::once_flag[]> ringed;
	// the coarse lattice's pages (streams_coarse.cpp): one maker each (the rest wait on its future)
	struct Pages
	{
		std::mutex lock;
		struct Entry
		{
			std::shared_future<std::shared_ptr<const Page>> made;
			uint64_t asked;
		};
		std::unordered_map<uint64_t, Entry> made;
		uint64_t tick = 0;
	} pages;
};

namespace streams {

// the nearest point of a branch to p (squares compared; one root)
inline Near nearest(const Streams::Branch &b, const V &p)
{
	Near n;
	int64_t best = INT64_MAX;
	size_t at = 0;
	fix at_t = 0;
	for (size_t i = 0; i + 1 < b.pts.size(); i++) {
		const V &a = b.pts[i], &c = b.pts[i + 1];
		const int64_t ex = c.x - a.x, ey = c.y - a.y, ez = c.z - a.z;
		const int64_t l2 = ex * ex + ey * ey + ez * ez;
		const int64_t along = (p.x - a.x) * ex + (p.y - a.y) * ey + (p.z - a.z) * ez;
		// (as clamp(along / l2) would: a divide only where it falls inside,
		// and in 64 bits where it fits)
		fix t = 0;
		if (l2 > 0 && along > 0)
			t = along >= l2 ? ONE
					: along < ((int64_t)1 << (62 - FRAC)) ? (fix)((along << FRAC) / l2)
										: (fix)(((__int128)along << FRAC) / l2);
		const int64_t dx = p.x - (a.x + (ex * t >> FRAC)), dy = p.y - (a.y + (ey * t >> FRAC)), dz = p.z - (a.z + (ez * t >> FRAC));
		const int64_t d2 = dx * dx + dy * dy + dz * dz;
		if (d2 < best) {
			best = d2;
			at = i;
			at_t = t;
		}
	}
	if (best == INT64_MAX)
		return n;
	const V &a = b.pts[at], &c = b.pts[at + 1];
	n.q = { a.x + ((c.x - a.x) * at_t >> FRAC), a.y + ((c.y - a.y) * at_t >> FRAC), a.z + ((c.z - a.z) * at_t >> FRAC) };
	n.d = (int64_t)isqrt((uint64_t)best) << (FRAC - SUB);
	n.b = &b;
	n.seg = at;
	n.t = at_t;
	n.bed = b.bed[at] + mulShift(b.bed[at + 1] - b.bed[at], at_t, FRAC);
	n.width = b.width[at] + mulShift(b.width[at + 1] - b.width[at], at_t, FRAC);
	return n;
}

} // namespace streams
} // namespace terragen
