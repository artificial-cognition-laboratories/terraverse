// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/fixed/fixed.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/sphere.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

namespace terragen {

struct Grid;
class Amplifier;
namespace streams {
struct Near;
}
class World;

/*
	The land below the grid's cells, cut from its streams
	(planning/sprint-116-land-by-the-book.md, phase 6b; after Dendry,
	Gaillard, Peytavie, Galin et al. 2019, from the paper).

	A tree of channels. Level 0 is the grid's: every cell's run to its
	receiver (a drawn river's line as ground() draws it, others smooth
	between the centres), its bed the grid's water. Each finer level is a
	lattice of cubes half as wide (four times the streams, each half as long):
	a hashed point in each cube lying on the ground is a node, and drains to
	its neighbour node lowest by slope on the land the coarser levels carved,
	or to a coarser channel when that's nearer or steeper. Its edge there is
	its channel, a curve running on through the nodes, its bed falling all the
	way; nodes draining to one merge, so a level's a tree, not crossing walks. Then the land: from the grid's
	smooth surface, each level's channels cut their valleys into what the
	coarser left, the land the lowest of them, so ridges stand where valleys
	meet. A channel carries water where what it drains, by the rain there,
	passes one threshold at every level.

	A pure function of the place: the same on every machine, seamless.
	What it builds is kept only to save the work.
*/
class Streams
{
public:
	struct Opts
	{
		const Grid &grid;
		const World &world;          // the rivers' runs (level 0)
		const Amplifier &amplifier;  // the grid's surface and channel steepness, smooth
		int64_t radius;              // blocks
		int64_t cell_blocks;         // blocks, fixed
		fix height;                  // blocks per unit of elevation
		fix metre;                   // blocks a metre
		uint32_t seed;
	};
	explicit Streams(Opts o);
	~Streams();
	Streams(const Streams &) = delete;
	Streams &operator=(const Streams &) = delete;

	struct Read
	{
		int64_t land = 0;            // blocks over the sea, fixed: the ground, cut
		// the widest wet channel here, if any
		int level = -1;              // 0 the grid's .. levels()
		int64_t bed = 0;             // its water's level, blocks, fixed
		int64_t width = 0;           // blocks, fixed
		int64_t from = 0;            // from its line, blocks, fixed
		int64_t freeboard = 0;       // how far its water stands under its valley's floor, blocks, fixed
		fix hillside = 0;            // −1 a valley floor .. 1 a ridge
	};
	// The land at a place, from `above` (the land there before its valleys,
	// blocks, fixed). `least`: no level finer than this (blocks, fixed): what
	// a far tile's cells are too wide to show.
	Read read(const Place &p, int64_t above, int64_t least = 0) const;
	// The branches near a place on each level (every level's that read() would
	// look through), and a read from such lists instead of the kept ones: what
	// a region hands its columns (sprint 141: the region test, phase 2)
	struct Branch;
	using Lists = std::vector<std::vector<const Branch *>>;
	Lists gather(const Place &p, int64_t least = 0) const;
	Read readFrom(const Place &p, int64_t above, int64_t least, const Lists &lists) const;
	// A cell's valley floor (blocks over the sea, fixed): its share of the
	// grid's surface is the cell's mean, its trunk runs a valley's depth at the
	// cell's scale under it; falling downstream, none under a lake or the sea
	int64_t floor(int32_t c) const { return m_floor[(size_t)c]; }
	int levels() const { return (int)m_spacing.size() - 1; }
	// The whole planet's regions of levels 1..`upto` made (read or built) and kept, on the machine's cores: what a
	// code decides, worked out once (sprint 151). `done` told each region finished. How many: regions(upto)
	void bake(int upto, const std::function<void()> &done) const;
	size_t regions(int upto) const;
	// its own, of every Streams made: what the threads' caches know it by
	uint64_t owner() const { return m_owner; }
	int64_t spacing(int level) const { return m_spacing[(size_t)level]; } // blocks

	struct Kept;
	struct Region; // (streams_detail.h)
	struct Page;   // a page of the coarse lattice (streams_detail.h)
	// regions held while branches in them are read: a thread's own few may
	// drop one as a read under it fetches others (sprint 150)
	using Held = std::vector<std::shared_ptr<const Region>>;
	struct Tile;   // (streams_detail.h)
	// what the coarse levels cut at a place: the land after them, and the
	// lowest bed that cut it (the land, where none did)
	struct Coarse
	{
		int64_t land = 0, lowest = 0; // blocks, fixed
	};
	struct V
	{
		int64_t x, y, z; // blocks, at detail::SUB fractional bits
	};

private:
	// the land carved by the levels below `upto` (blocks, fixed), and the
	// widest wet channel within `within` blocks (fixed) of the place
	// What the coarse levels (under COARSE_LEVELS) cut at a place, read off a
	// lattice COARSE_STEP blocks apart (streams_coarse.cpp): the land after
	// them, and the lowest bed that cut it (the land, where none did)
	Coarse coarseAt(const Place &p, int64_t above) const;
	Coarse coarseExact(const Place &p) const; // a node's
	// the lattice's page holding node i, j of a face: this thread's last few, else the kept ones, else read from
	// what's kept on disk, else made and kept (sprint 151)
	const Page &pageOf(int face, int64_t i, int64_t j) const;
	std::shared_ptr<const Page> fetchPage(int face, int64_t pi, int64_t pj) const;
	std::shared_ptr<Page> makePage(int face, int64_t pi, int64_t pj) const;
	struct Carving
	{
		int64_t above;                 // the land before, blocks (fixed)
		int upto;                      // levels under this
		Read *wet = nullptr;           // the widest wet channel, if wanted
		int64_t within = 0;            // …within this of the place (blocks, fixed)
		const Lists *lists = nullptr;  // the branches to visit, else the kept ones
		const Coarse *coarse = nullptr; // the coarse levels' cut, read off the lattice: they're visited only for their water
		stages::Stage stage = stages::Stage::StreamsCarve; // (what it's timed as: who asked)
	};
	struct Cut
	{
		int64_t land, lowest; // blocks, fixed; lowest INT64_MAX: nothing cut
	};
	Cut cut(const V &p, const Carving &c) const;
	// the land a branch is grown on: the grid's smooth surface, cut by the
	// levels under `upto`, exactly
	int64_t carve(const V &p, int upto) const;
	int upto(int64_t least) const; // the levels a read at `least` looks through
	// the grid's fields at a place, straight across its triangle of cells
	// (the edges read them dozens of times each: the amplifier's smooth
	// kernel was most of their time)
	struct Here
	{
		std::array<int32_t, 3> cells;
		std::array<fix, 3> weights;
		fix of(const std::vector<fix> &field) const;
	};
	Here here(const V &p) const;
	int64_t depth(const Here &h, int level) const; // a valley's depth at a level's scale
	fix water(const Here &h) const; // what runs off, of a cell's average rain
	bool frozen(const Here &h) const; // under ice the year round
	bool wet(int level, int64_t i, int64_t j, int64_t l, int64_t cells) const; // whether a node's channel carries water
	// A level's region: REGION³ index blocks of its cubes, each cube's branches,
	// built whole by one thread and never changed (streams_regions.cpp). Read
	// through this thread's own few, so a read takes no lock (sprint 141, phase 5)
	const std::shared_ptr<const Region> &regionAt(int level, int64_t ri, int64_t rj, int64_t rl) const;
	// the branches through a cube and the 26 round it, each once, in the order
	// they're filed: this thread's last of each level kept (every column in a
	// cube asks the same), holding the regions they're in (and added to held,
	// for a caller keeping the branches past another read)
	const std::vector<const Branch *> &around(int level, int64_t ci, int64_t cj, int64_t cl, Held *held = nullptr) const;
	std::shared_ptr<const Region> fetch(int level, int64_t ri, int64_t rj, int64_t rl) const;
	std::shared_ptr<Region> build(int level, int64_t ri, int64_t rj, int64_t rl) const;
	// a region read from what's kept (loadKept), else built and kept (streams_kept.cpp; sprint 151)
	std::shared_ptr<const Region> made(int level, int64_t ri, int64_t rj, int64_t rl) const;
	bool keptRegion(int level, int64_t ri, int64_t rj, int64_t rl) const; // there to be read
	// A level's work in passes, each built a tile of TILE³ cubes at once into a
	// flat array by one thread, never changed after, reading only earlier
	// passes and coarser levels (streams_tiles.cpp; sprint 141, phase 9)
	enum class Pass { Nodes, Here, Ahead, Areas, Edges, Count };
	const Tile &tileAt(int level, Pass pass, int64_t i, int64_t j, int64_t l) const; // the tile holding cube i, j, l
	enum class Wait { Yes, No };
	std::shared_ptr<const Tile> obtain(int level, Pass pass, int64_t ti, int64_t tj, int64_t tl, Wait wait) const;
	void prepare(int level, Pass pass, int64_t ti, int64_t tj, int64_t tl, int64_t from, int64_t to) const;
	std::shared_ptr<const Tile> makeTile(int level, Pass pass, int64_t ti, int64_t tj, int64_t tl) const;
	std::shared_ptr<const Branch> grown(int level, int64_t i, int64_t j, int64_t l) const;
	struct Node;
	Node node(int level, int64_t i, int64_t j, int64_t l) const;
	Node makeNode(int level, int64_t i, int64_t j, int64_t l) const;
	struct Choice;
	// Where a node drains. Ahead: only to a neighbour that itself has a way out
	// (its Here choice), so a stream doesn't end in a pit; Here: any way out. Each
	// reads only its own node's neighbours, never a chain (sprint 141: bounded)
	enum class Look { Ahead, Here };
	Choice choice(int level, int64_t i, int64_t j, int64_t l, Look look = Look::Ahead) const;
	Choice makeChoice(int level, int64_t i, int64_t j, int64_t l, Look look) const;
	// what drains through it, cells (fixed): its own and its upstream's, AREA_REACH nodes up
	int64_t area(int level, int64_t i, int64_t j, int64_t l) const;
	int64_t upstream(int level, int64_t i, int64_t j, int64_t l, int reach) const;
	int64_t bedAt(int level, const Node &n) const;
	// the nearest channel of the levels under `level` to p (streams_detail.h's Near)
	streams::Near joinOf(int level, const V &p) const; // where a node's channel starts, blocks (fixed)
	std::shared_ptr<const Branch> edge(int level, int64_t i, int64_t j, int64_t l) const; // (streams_grow.cpp)
	std::shared_ptr<const Branch> run(int32_t c) const;
	// the channels near a place on a level (their regions added to held, to
	// keep them past another read: level 0's are kept for good)
	void near(const V &p, const Here &h, int level, const std::function<void(const Branch &)> &f, Held *held = nullptr) const;
	V toV(const Place &p) const;
	Place toPlace(const V &v) const;
	V ground(V v) const; // onto the sphere's surface

	const Grid &m_grid;
	const World &m_world;
	const Amplifier &m_amplifier;
	int64_t m_radius, m_cell_blocks;
	int64_t m_coarse_nodes;            // the coarse lattice: nodes along a face of the cube
	int m_coarse_levels;               // the levels it holds
	fix m_height;
	uint32_t m_seed;
	uint64_t m_owner;
	std::vector<int64_t> m_spacing;  // blocks, [0] the grid's
	std::vector<fix> m_scale;        // each level's depth, of the grid's: (L / half a cell)^FALL
	std::vector<int32_t> m_main;     // each cell's biggest donor (−1 none)
	std::vector<int64_t> m_floor;    // blocks, fixed (floor())
	std::unique_ptr<Kept> m_kept;
};

} // namespace terragen
