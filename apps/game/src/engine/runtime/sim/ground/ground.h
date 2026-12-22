// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/constants.h"
#include "library/platform/base/irr_aabb3d.h"
#include "library/platform/base/irr_v3d.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include "src/engine/build/define/content/nodedef.h"
#include "library/universe/form/shape/shape.h"
#include <array>
#include <cmath>
#include <optional>
#include <vector>

/*
	Ground: the shape natural loose ground takes. Undisturbed loose ground
	(dirt, sand, gravel, snow, clay: the `loose` group) is a height field
	to a sixteenth of a block, drawn and stood on in voxels of a sixteenth. Nothing is stored: a loose block
	with nothing walkable over it takes its shape from the columns round
	it, every time it's asked.

	The field is at column corners, where four columns meet. A corner's
	height, for one column, is the average of the surfaces of the columns
	there that are within a block of each other (its cluster), each to the
	sixteenth the world model stood it at (Rises, sprint 128): a step of
	one block is a ramp, a drop of two a cliff. Ground never climbs a solid
	(a block built on it, a trunk, rock): only solids at or below its own
	level join the average. It's never lowered under
	the column's own surface where a column there is higher, or solid at
	the same height: a face hidden against a full block stays hidden. A
	function of the four columns alone, so every column at a corner, in
	any map block, agrees.

	A column's top block is only lowered within its own cell; where the
	ground rises it fills into the air cell above it (up to a block).

	Natural ground is one field (sprint 129): where all four columns at a
	corner are natural (their rises kept), the corner is their fine heights'
	plain average, no clusters, and the field runs down through the loose
	blocks under a column's top (up to REACH of them): each a slice of it
	(Ground::top answers for them too), empty above the field, whole under
	it. It never cuts into what isn't loose: over rock, it stands no lower
	than the loose blocks go. Natural rock is the field's too: its top and
	the rock under it are cut as loose ground is, so a cliff's face is a
	steep slope at sixteenths, not stairs. Rock that isn't natural (built,
	or under what was built) keeps its block.
*/
namespace ground {

constexpr int STEPS = 16; // a block's sixteenths
// Whether natural ground is smoothed at all (2026-12-22): off, every block is whole, as Luanti's, and the land is
// metre blocks to dig and build on. The field, the rises the generator keeps and everything that reads a Top stay,
// for when it's on again (or for vehicles alone); one switch, the same on server and client, which each world's
// definitions carry (NodeDefManager::smooth_ground) so a test of the field can turn it on for its own.
// On again (2026-12-22), at quarters: each GRAIN × GRAIN of a top's columns stands as one, the field at its middle
// to the nearest GRAIN sixteenths, so the land steps by quarter-metre voxels.
constexpr bool SMOOTH = true;
constexpr int GRAIN = 4;
// Whether loose ground slumps and is pressed (piles, sprint 84): off (2026-12-22), it keeps its blocks.
constexpr bool SLUMPS = false;
// Which ground is smoothed: any loose ground (and natural rock), or only natural ground, what nobody's dug or built
// (2026-12-22, as Luanti: a block dug leaves whole blocks, and the field doesn't run into the hole). A world's
// definitions carry it (NodeDefManager::ground_natural), so a test of the field laid out by hand can smooth it all.
enum class Joins : uint8_t { Loose, Natural };
constexpr Joins JOINS = Joins::Natural;

enum class Kind : uint8_t {
	None,  // nothing walkable near: open air, water
	Loose, // grains: takes the field's shape
	Solid, // keeps its block's shape
};

// One column at a corner: what its surface is, its level (the block under
// it is at top - 1), and for loose ground, the sixteenths it stands over
// that level (−8..7: where the world model put it, ground::Rises; 0 once
// it's been dug or built on)
struct Column
{
	Kind kind;
	int top;
	std::optional<int> rise; // natural ground's (Rises): none, dug or built
	int fine() const { return top * STEPS + rise.value_or(0); }
	// natural ground, loose or rock (sprint 129: the world model's, its rise kept)
	bool natural() const { return kind != Kind::None && rise.has_value(); }
};

// A corner's height, in sixteenths of the world (a level × STEPS), for the
// column `own` of the four there.
int corner(const std::array<Column, 4> &around, size_t own, Joins joins = Joins::Loose);

// How far a column's surface is looked for, up and down, and how many blocks
// under its top natural ground's field may run down through: a drop between
// neighbours deeper than this is the only place a block's flat side shows.
// (15: a slice looks 15 up, its surface 16 round that: within the mesher's
// two-block halo up and down, MESH_HALO_Y.)
constexpr int REACH = 15;

/*
	A smoothed block's top, in voxels: STEPS × STEPS columns of a sixteenth,
	each standing to a sixteenth (0..2·STEPS above the block's base: it may
	rise into the cell above). Each is the field at its middle: the plane
	through the block's corners (two triangles, split from corner 0 to 3),
	to the nearest sixteenth.

	Corners: 0 (−x −z), 1 (+x −z), 2 (−x +z), 3 (+x +z). Sides: 0 −x
	(corners 0, 2), 1 +x (1, 3), 2 −z (0, 1), 3 +z (2, 3): where the
	neighbour's field stands at each of the side's two corners, in that order
	(the block's own sixteenths). A neighbour's voxels along the side stand
	no lower than the line between them less `EDGE` (the field rises at most
	two blocks across one: a sixteenth over half a voxel, half a sixteenth
	rounding): a wall from there up to ours, where ours is higher, meets it.
*/
struct Top
{
	std::array<int, 4> corners;
	std::array<std::array<int, 2>, 4> sides;
	std::array<std::array<u8, STEPS>, STEPS> cells; // [x][z]
	// where the ground's surface lies in this block: a top is drawn there
	// (not where the field's over it, a slice's; nor under it, where the
	// block below takes it)
	std::array<std::array<bool, STEPS>, STEPS> surface;
	// blocks under its column's top (0: the top; more, a slice of natural
	// ground under it), and how many loose blocks under it the field may
	// run down into
	int below = 0, open = 0;

	// The cells and surface from the corners: up to `ceiling` sixteenths
	// (2·STEPS a top, STEPS a slice). Whether any of the field crosses it.
	bool build(int ceiling);
	// The slice of this top `k` blocks down its column (1..open): none
	// where the field stands over all of it (a whole block).
	std::optional<Top> slice(int k) const;

	// The voxel column's height under (x, z) within the block (0..1 each),
	// in blocks: what's drawn and stood on.
	float height(float x, float z) const;
	// The field (the plane through the corners) at (x, z), in sixteenths.
	float field(float x, float z) const;
	// Where the neighbour across side s stands no lower than, at voxel k
	// along it (from the side's first corner), in sixteenths.
	int beside(int s, int k) const;
	// What's stood on: a box from the block's base up to the columns, one
	// a rectangle of one height; node coordinates (from its centre, BS).
	void boxes(std::vector<aabb3f> &out) const;
	// What's met, as the field is (sprint 144: the voxels' sixteenth steps were kerbs a wheel
	// was thrown by): under each of its two triangles, from the block's base up to the plane
	// through its corners, within 0..`ceiling` sixteenths. Each a convex solid, as its corners'
	// points; node coordinates (from its centre, BS). None where the field's under the base.
	std::vector<std::vector<v3f>> solids(int ceiling) const;
	// The columns as sixteenths of the block's own cell (layer 0) or of the
	// cell above it (1): what it's cut from, the first time it's cut.
	shape::Shape shape(int layer) const;
};

constexpr int EDGE = 2 + GRAIN; // (and a quarter's rounding: a column may stand that far under the field)

// How the rule reads a cut node: as its material where at least half of it
// is there, else as open. A block's first cut keeps the shape it had
// (Top::shape), and its neighbours read it as before: its own cell
// (mostly there) as ground, the cell above (mostly not) as air.
inline MapNode seen(const MapNode &n, const shape::Shape *cut)
{
	return cut && !cut->half() ? MapNode(CONTENT_AIR) : n;
}

constexpr int SIDE_CORNERS[4][2] = { { 0, 2 }, { 1, 3 }, { 0, 1 }, { 2, 3 } };
constexpr int SIDE_DIR[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };

class Ground
{
public:
	explicit Ground(const NodeDefManager &ndef) : m_ndef(ndef) {}

	Kind kind(const MapNode &n) const;

	/*
		The top of the block at p if it's smoothed: loose, with nothing
		walkable over it. `get(v3s16) → MapNode` reads the world (a voxel
		manipulator, a map). `cube(v3s16) → bool`: a cell that keeps its
		cube whatever it is (an atlas's cut cell): solid to the rule.
		`rise(v3s16) → int`: the sixteenths a loose node's ground stands
		over its face (its block's Rises).
	*/
	template <class Get, class Cube, class Rise>
	std::optional<Top> top(const Get &get, const Cube &cube, const Rise &rise, v3s16 p) const
	{
		return top(get, cube, rise, p, [](v3s16, const auto &work) { return work(); });
	}
	// The same, each column's surface asked of `memo(q, work)`, which returns work() or what it
	// gave before for q: every block under a surface reads it (a mesher, its slices: 15 a column).
	template <class Get, class Cube, class Rise, class Memo>
	std::optional<Top> top(const Get &get, const Cube &cube, const Rise &rise, v3s16 p, const Memo &memo) const
	{
		return top(get, cube, rise, p, memo, [](s16, s16, int, const auto &work) { return work(); });
	}
	// ... and each column's surface found asked of `columns(x, z, near, work)`, which returns work() or what it gave
	// before for that column and height: every surface reads the 4 × 4 columns round it, each searched up and down
	// (sprint 135: a block's heights were 5 ms, most of it searching the same columns again)
	template <class Get, class Cube, class Rise, class Memo, class Columns>
	std::optional<Top> top(const Get &get, const Cube &cube, const Rise &rise, v3s16 p, const Memo &memo,
			const Columns &columns) const;
	// (ground with no cut cells and none natural: what a test lays out)
	template <class Get>
	std::optional<Top> top(const Get &get, v3s16 p) const
	{
		return top(get, [](v3s16) { return false; }, [](v3s16) { return std::optional<int>(); }, p);
	}

private:
	// The top of a column's top block p (nothing walkable over it)
	template <class Get, class Cube, class Rise, class Columns>
	std::optional<Top> surface(const Get &get, const Cube &cube, const Rise &rise, v3s16 p, const Columns &columns) const;

	// The column at (x, z)'s surface nearest to level `near` (ties: the
	// higher), within REACH; past it, a wall (ground all the way up) or
	// nothing. A column not all known (a block not here yet) is a wall: the
	// ground beside it isn't lowered against what may be a full block (it's
	// remeshed when that comes).
	template <class Get, class Cube, class Rise>
	Column column(const Get &get, const Cube &cube, const Rise &rise, s16 x, s16 z, int near) const;

	// (what isn't loaded yet covers what's under it, as the mesher draws no face toward it: read as open, a block
	// whose upper neighbour hadn't come had a surface across its top layer, drawn from its heights as a flat sheet
	// in the hill, against the sky, till that block came and it was meshed again)
	bool walkable(const MapNode &n) const { return n.getContent() == CONTENT_IGNORE || m_ndef.get(n).walkable; }

	const NodeDefManager &m_ndef;
};

template <class Get, class Cube, class Rise>
Column Ground::column(const Get &get, const Cube &cube, const Rise &rise, s16 x, s16 z, int near) const
{
	// any of its reach not loaded: a wall. What isn't loaded is a whole map block, so one node of each it passes is
	// read (2026-12-22: every node of the reach was, every column, hundreds of reads a block, most of a dig's cost)
	const Column wall{ Kind::Solid, near + REACH + 1 };
	for (int y = near - REACH - 1; y <= near + REACH; y = (y - (y & (MAP_BLOCKSIZE - 1))) + MAP_BLOCKSIZE)
		if (get(v3s16(x, y, z)).getContent() == CONTENT_IGNORE)
			return wall;
	if (get(v3s16(x, near + REACH, z)).getContent() == CONTENT_IGNORE)
		return wall;
	for (int d = 0; d <= REACH; d++) {
		for (int top : { near + d, near - d }) {
			const v3s16 under(x, top - 1, z);
			const MapNode below = get(under), at = get(v3s16(x, top, z));
			if (walkable(below) && !walkable(at)) {
				const Kind k = cube(under) ? Kind::Solid : kind(get(under));
				return { k, top, k != Kind::None ? rise(under) : std::nullopt };
			}
			if (d == 0)
				break;
		}
	}
	if (walkable(get(v3s16(x, near + REACH, z))))
		return wall;
	return { Kind::None, near - REACH - 1 };
}

template <class Get, class Cube, class Rise, class Memo, class Columns>
std::optional<Top> Ground::top(const Get &get, const Cube &cube, const Rise &rise, v3s16 p, const Memo &memo,
		const Columns &columns) const
{
	if (!m_ndef.smooth_ground)
		return std::nullopt;
	const auto surfaceOf = [&](v3s16 q) { return memo(q, [&]() { return surface(get, cube, rise, q, columns); }); };
	const Kind own = kind(get(p));
	if (own == Kind::None || cube(p))
		return std::nullopt;
	if (!walkable(get(p + v3s16(0, 1, 0)))) {
		// (a solid's top only where it's natural: rock, not what's built; loose ground's too, if only that joins)
		if ((own == Kind::Solid || m_ndef.ground_natural) && !rise(p))
			return std::nullopt;
		return surfaceOf(p);
	}
	// under natural ground: its slice of the field, if the field reaches it
	for (int k = 1; k <= REACH; k++) {
		const v3s16 q = p + v3s16(0, k, 0);
		if (kind(get(q)) == Kind::None || cube(q))
			return std::nullopt;
		if (!walkable(get(q + v3s16(0, 1, 0)))) {
			if (!rise(q))
				return std::nullopt;
			const std::optional<Top> t = surfaceOf(q);
			return t && k <= t->open ? t->slice(k) : std::nullopt;
		}
	}
	return std::nullopt;
}

template <class Get, class Cube, class Rise, class Columns>
std::optional<Top> Ground::surface(const Get &get, const Cube &cube, const Rise &rise, v3s16 p, const Columns &columns) const
{
	const int own = p.Y + 1;
	const int base = p.Y * STEPS;

	// the 4 × 4 columns round the block's corners, (−1..2) each way
	std::array<std::array<Column, 4>, 4> cols;
	for (int a = 0; a < 4; a++)
		for (int b = 0; b < 4; b++)
			cols[a][b] = (a == 1 && b == 1) ? Column{ kind(get(p)), own, std::optional<int>(rise(p)) }
					: columns((s16)(p.X - 1 + a), (s16)(p.Z - 1 + b), own,
							  [&]() { return column(get, cube, rise, p.X - 1 + a, p.Z - 1 + b, own); });

	// the height, for column (a, b) of the grid, of its corner (cx, cz)
	auto at = [&](int a, int b, int cx, int cz) {
		const Column &c = cols[a][b];
		if (c.kind != Kind::Loose && !c.natural())
			return c.top * STEPS; // (what's built keeps its block)
		int x0 = a + cx - 1, z0 = b + cz - 1; // the corner's columns
		std::array<Column, 4> around = {
			cols[x0][z0], cols[x0 + 1][z0], cols[x0][z0 + 1], cols[x0 + 1][z0 + 1] };
		return corner(around, (1 - cx) + 2 * (1 - cz), m_ndef.ground_natural ? Joins::Natural : Joins::Loose);
	};

	Top t;
	// natural ground's field may run down through the blocks under it (loose or rock)
	if (cols[1][1].natural())
		while (t.open < REACH && kind(get(p - v3s16(0, t.open + 1, 0))) != Kind::None && !cube(p - v3s16(0, t.open + 1, 0)))
			t.open++;
	for (int i = 0; i < 4; i++)
		t.corners[i] = std::max(at(1, 1, i & 1, i >> 1) - base, -t.open * STEPS);
	for (int s = 0; s < 4; s++) {
		int a = 1 + SIDE_DIR[s][0], b = 1 + SIDE_DIR[s][1];
		for (int k = 0; k < 2; k++) {
			int i = SIDE_CORNERS[s][k];
			int cx = i & 1, cz = i >> 1;
			// the same world corner, seen from the neighbour; one two or
			// more lower is past where its own corners can be read from
			// here (its cluster reaches beyond REACH): its lowest, so the
			// wall reaches into its ground rather than short of it
			const Column &n = cols[a][b];
			// (natural on both sides: one field, its corner is read as is)
			const bool field = cols[1][1].natural() && n.natural();
			t.sides[s][k] = (!field && (n.kind == Kind::Loose || n.natural()) && own - n.top >= 2)
					? (n.top - 1) * STEPS - base
					: at(a, b, cx - SIDE_DIR[s][0], cz - SIDE_DIR[s][1]) - base;
		}
	}
	t.build(2 * STEPS);
	return t;
}

} // namespace ground
