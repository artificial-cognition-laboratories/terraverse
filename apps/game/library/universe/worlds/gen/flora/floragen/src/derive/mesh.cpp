// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/derive/mesh.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/beams.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/bones.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/fruits.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/paint.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/shell.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/shade.h"
#include <algorithm>
#include <array>
#include <optional>
#include <cmath>
#include <map>
#include <unordered_map>

namespace flora::mesh {

namespace {

const int TILTS = 9; // leaf templates: tilts from straight down to straight up
const int32_t GRAINS[] = { 16, 8, 4, 2, 1 };
const int32_t FINEST = GRAINS[0];
// a coarser grain's made from one this many times finer (what's left of a point filling a whole cell: an eighth of
// the coarse one's, unseen; laid at the finest, a crown at whole blocks took 64 times the cells)
const int32_t FINER_BY = 4;
// how much of a sheet of fine cells crossing a coarse cell fills it: as much as keeps a coarser plant the size of its
// finest (TestFlora: half kept them a little small, any at all a voxel too large)
const float SHEET = 0.4f;
const float LEAF_VOXELS = 6; // a leaf's length in voxels below which it's a blob, not a leaf

// voxels to a block from which a crack a voxel wide is filled (shell::Fill::Gaps): too fine to see into
const int32_t GAPS_FROM = 4;
const int32_t FLECKS_FROM = 4; // cells to a block: this fine or finer, each cell flecked (derive/shell.h: Laid::flecked)

const float THINNEST = 0.5f / 16; // a flower's stalk's half-width, blocks
const float FRUIT_SHARE = 0.25f;  // of the budget, what its fruit may take before it's laid coarser

struct F
{
	float x, y, z;
};
F operator+(F a, F b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
F operator-(F a, F b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
F operator*(F a, float k) { return { a.x * k, a.y * k, a.z * k }; }
float dot(F a, F b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
F cross(F a, F b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
F normalised(F a);
F real(V v) { return { v.x / 65536.f, v.y / 65536.f, v.z / 65536.f }; }

using Cell = std::array<int32_t, 3>;

// A leaf laid as voxels once, at one tilt and grain: its cells, and their open faces, in its own voxels, its way +x.
struct Template
{
	std::map<Cell, Part> cells;
	std::vector<Quad> quads;
};

class Builder
{
public:
	Builder(const Graph &g, const Opts &o) : g(g), opts(o), find(g) {}

	Mesh build();
	std::vector<Voxel> cells();

private:
	const Graph &g;
	const Opts &opts;
	const bones::Finder find;
	Mesh m_mesh;
	int32_t m_bone = -1; // what the quads being made ride

	F at(V v) const; // a point of the plant, in blocks from its foot
	void box(F from, F to, F side, F up, float half, Part part);
	void face(F middle, F u, F v, F normal, Part part);
	void leaves();
	std::vector<Quad> shaped(const std::vector<int> &tilts, std::map<int, Template> &made, float size, int32_t grain) const;
	std::vector<Quad> merged(const std::vector<int> &tilts, std::map<int, Template> &made, float size, int32_t grain) const;
	void flowers();
	void voxels();
	// A grid as the world's, `grain` cells to a block: each cell its part and the bone it rides. Hashed: laid a point
	// at a time, a crown's tens of thousands of cells in an ordered map were a third of growing a far tile's tree
	// (ordered only for its faces: facesOf)
	struct Grid
	{
		int32_t grain;
		shell::Cells cells;
		shell::Riding riding;
		void lay(Cell c, Part part, int32_t bone);
		Cell of(F p) const;
	};
	void layLeaves(Grid &grid, const std::vector<int> &tilts, std::map<int, Template> &made, float size) const;
	void layRod(Grid &grid, F from, F to, float half, Part part, int32_t bone, bool kept = false) const;
	std::vector<Quad> facesOf(const Grid &grid) const;
	Grid laidOut();
	Grid gapped(Grid grid) const;
	void coarsened(const Grid &fine, Grid &out) const;
	Template laid(int tilt, float size, int32_t grain) const;
};

int tiltOf(F way);
fix reference(const std::vector<Graph::Leaf> &leaves);
int32_t finest(float size);

} // namespace

Mesh build(const Graph &graph, const Opts &opts)
{
	return Builder(graph, opts).build();
}

std::vector<Voxel> voxels(const Graph &graph, int32_t grain, Wood wood)
{
	Opts o;
	o.leaves = Leaves::Voxels;
	o.leaf_grain = grain;
	o.wood = wood;
	return Builder(graph, o).cells();
}

namespace {

Mesh Builder::build()
{
	const std::vector<Beam> all = beams(g);
	for (size_t i = 0; i < all.size() && opts.leaves != Leaves::Voxels; i++) {
		const Beam &b = all[i];
		if (opts.wood == Wood::None || (opts.wood == Wood::Thin && solid(b, g.grain)))
			continue;
		m_bone = (int32_t)i;
		box(at(b.from), at(b.to), real(b.side), real(b.up), b.half / 65536.f / g.grain, b.part);
		m_mesh.beams++;
	}
	m_bone = -1;
	if (opts.leaves == Leaves::Voxels)
		voxels();
	else {
		// its fruit first, as fine as its share of the budget allows whatever its leaves' grain (a fruit's a hand's
		// size: at a crown's quarter blocks it's a cube), its leaves in what's left
		const fruits::Fitted fruit = fruits::fitted(g, find, { std::begin(GRAINS), std::end(GRAINS) }, (size_t)(opts.budget * FRUIT_SHARE), FLECKS_FROM,
				opts.picked);
		m_mesh.quads.insert(m_mesh.quads.end(), fruit.quads.begin(), fruit.quads.end());
		leaves();
		flowers();
	}
	paint::apply(m_mesh.quads, g, all);
	return std::move(m_mesh);
}

F Builder::at(V v) const
{
	const bones::F3 p = bones::place(g, v);
	return { p[0], p[1], p[2] };
}

// A square beam between two ends' middles, its faces toward ±side and ±up.
void Builder::box(F from, F to, F side, F up, float half, Part part)
{
	const F middle = (from + to) * 0.5f, along = (to - from) * 0.5f, e1 = side * half, e2 = up * half;
	const F way = dot(along, along) > 1e-12f ? normalised(along) : F{ 0, 1, 0 };
	const F ends = dot(along, along) > 1e-12f ? along : way * half;
	for (const float s : { 1.f, -1.f }) {
		face(middle + e1 * s, e2, ends, side * s, part);
		face(middle + e2 * s, ends, e1, up * s, part);
		face(middle + ends * s, e1, e2, way * s, part);
	}
}

// A quad about `middle` spanning ±u, ±v; turned to face `normal`.
void Builder::face(F middle, F u, F v, F normal, Part part)
{
	if (dot(cross(u, v), normal) < 0)
		std::swap(u, v);
	const F c[4] = { middle - u - v, middle + u - v, middle + u + v, middle - u + v };
	Quad q;
	for (int k = 0; k < 4; k++)
		q.corner[k] = { c[k].x, c[k].y, c[k].z };
	q.normal = { normal.x, normal.y, normal.z };
	q.part = part;
	q.bone = m_bone;
	m_mesh.quads.push_back(q);
}

void Builder::leaves()
{
	if (g.leaves.empty())
		return;
	const float size = reference(g.leaves) / 65536.f / g.grain; // blocks
	std::vector<int> tilts;
	for (const Graph::Leaf &l : g.leaves)
		tilts.push_back(tiltOf(real(l.out)));
	// as fine as the budget allows; a plant whose leaves are each their own shape never so coarse a leaf loses it
	// (LEAF_VOXELS long): over the budget there, they're merged (only its outside drawn) instead. (A crown's merged
	// already: a canopy of a thousand leaves reads by its outline, and coarsens by the budget alone.)
	const int32_t keeps = opts.leaves == Leaves::Shaped ? finest(size) : 0;
	std::vector<Quad> quads;
	std::map<int, Template> made;
	Leaves how = opts.leaves;
	for (const int32_t grain : GRAINS) {
		if (opts.leaf_grain && grain != opts.leaf_grain)
			continue;
		made.clear();
		quads = how == Leaves::Merged ? merged(tilts, made, size, grain) : shaped(tilts, made, size, grain);
		m_mesh.leaf_grain = grain;
		const auto fits = [&] { return m_mesh.quads.size() + quads.size() <= opts.budget; };
		if (fits() || opts.leaf_grain)
			break;
		if (grain <= keeps && how == Leaves::Shaped) {
			// (merged at this grain; if even that's over, coarser, merged)
			how = Leaves::Merged;
			made.clear();
			quads = merged(tilts, made, size, grain);
			if (fits())
				break;
		}
	}
	m_mesh.templates = made.size();
	m_mesh.quads.insert(m_mesh.quads.end(), quads.begin(), quads.end());
}

// Each leaf its template's faces, turned to its way and scaled to its size.
std::vector<Quad> Builder::shaped(const std::vector<int> &tilts, std::map<int, Template> &made, float size, int32_t grain) const
{
	std::vector<Quad> out;
	for (size_t i = 0; i < g.leaves.size(); i++) {
		const Graph::Leaf &l = g.leaves[i];
		auto found = made.find(tilts[i]);
		if (found == made.end())
			found = made.emplace(tilts[i], laid(tilts[i], size, grain)).first;
		const F way = real(l.out), base = at(l.at);
		const float yaw = std::atan2(way.z, way.x), c = std::cos(yaw), s = std::sin(yaw);
		const float k = l.size / 65536.f / g.grain / size / grain; // template voxels to blocks
		const auto turn = [&](F p) { return F{ p.x * c - p.z * s, p.y, p.x * s + p.z * c }; };
		const int32_t bone = find.leaf(i);
		for (Quad q : found->second.quads) {
			q.bone = bone;
			for (auto &corner : q.corner) {
				const F p = base + turn(F{ corner[0], corner[1], corner[2] } * k);
				corner = { p.x, p.y, p.z };
			}
			const F n = turn({ q.normal[0], q.normal[1], q.normal[2] });
			q.normal = { n.x, n.y, n.z };
			out.push_back(q);
		}
	}
	return out;
}

// Every leaf's cells in one grid of `grain` to a block: only the crown's outside is drawn.
std::vector<Quad> Builder::merged(const std::vector<int> &tilts, std::map<int, Template> &made, float size, int32_t grain) const
{
	Grid grid{ grain, {}, {} };
	layLeaves(grid, tilts, made, size);
	return facesOf(grid);
}

// Each leaf's template's cells, turned to its way and scaled to its size, into the grid.
void Builder::layLeaves(Grid &grid, const std::vector<int> &tilts, std::map<int, Template> &made, float size) const
{
	for (size_t i = 0; i < g.leaves.size(); i++) {
		const Graph::Leaf &l = g.leaves[i];
		auto found = made.find(tilts[i]);
		if (found == made.end())
			found = made.emplace(tilts[i], laid(tilts[i], size, grid.grain)).first;
		const F way = real(l.out), base = at(l.at);
		const float yaw = std::atan2(way.z, way.x), c = std::cos(yaw), s = std::sin(yaw);
		const float k = l.size / 65536.f / g.grain / size / grid.grain; // template voxels to blocks
		const int32_t bone = find.leaf(i);
		for (const auto &[cell, part] : found->second.cells) {
			const F p{ (float)cell[0] * k, (float)cell[1] * k, (float)cell[2] * k };
			grid.lay(grid.of(base + F{ p.x * c - p.z * s, p.y, p.x * s + p.z * c }), part, bone);
		}
	}
}

// A square rod's cells, from one end's middle to the other's, `half` blocks either side; none if it's thinner than
// half a cell (a twig is nothing a block across) unless the grid's the finest, or it's `kept` (the map's wood).
void Builder::layRod(Grid &grid, F from, F to, float half, Part part, int32_t bone, bool kept) const
{
	if (2 * half * grid.grain < 0.5f && grid.grain < GRAINS[0] && !kept)
		return;
	const F d = to - from;
	const int steps = std::max(1, (int)std::ceil(std::sqrt(dot(d, d)) * grid.grain * 2));
	const int r = std::max(0, (int)std::floor(half * grid.grain));
	// (a step's cube mostly the last's: only the cells it didn't cover laid, as laying one again changes nothing, one
	// rod's part and bone throughout. All of each cube, a thick stem at sixteenths was most of a plant's time)
	Cell had_lo{ 1, 1, 1 }, had_hi{ 0, 0, 0 }; // (none yet)
	const auto covered = [&](int x, int y, int z) {
		return x >= had_lo[0] && x <= had_hi[0] && y >= had_lo[1] && y <= had_hi[1] && z >= had_lo[2] && z <= had_hi[2];
	};
	for (int k = 0; k <= steps; k++) {
		const F p = from + d * ((float)k / steps);
		Cell lo, hi;
		if (kept) {
			// the map's wood: every cell its width reaches into, as the generator cuts it into nodes
			lo = grid.of(p - F{ half, half, half });
			hi = grid.of(p + F{ half, half, half });
		} else {
			const Cell c = grid.of(p);
			lo = { c[0] - r, c[1] - r, c[2] - r };
			hi = { c[0] + r, c[1] + r, c[2] + r };
		}
		if (lo == had_lo && hi == had_hi)
			continue;
		for (int x = lo[0]; x <= hi[0]; x++)
			for (int y = lo[1]; y <= hi[1]; y++)
				for (int z = lo[2]; z <= hi[2]; z++)
					if (!covered(x, y, z))
						grid.lay({ x, y, z }, part, bone);
		had_lo = lo;
		had_hi = hi;
	}
}

// The cells' open faces, each riding its cell's bone. (Cells as the map's: x and z centred on their middles, y from
// their floors.)
// Its outside alone, merged (derive/shell.h): what's hidden filled, at a quarter of a block or finer its cracks too
std::vector<Quad> Builder::facesOf(const Grid &grid) const
{
	const float size = 1.f / grid.grain;
	return shell::faces({ /*cells*/ grid.cells, /*riding*/ grid.riding, /*size*/ size, /*origin*/ { -0.5f * size, 0, -0.5f * size },
							/*flecked*/ grid.grain >= FLECKS_FROM },
			grid.grain >= GAPS_FROM ? shell::Fill::Gaps : shell::Fill::Inside);
}

void Builder::Grid::lay(Cell c, Part part, int32_t bone)
{
	const auto [had, fresh] = cells.try_emplace(c, part);
	if (!fresh && info(part).rank > info(*had).rank)
		*had = part;
	riding.try_emplace(c, bone);
}

Cell Builder::Grid::of(F p) const
{
	return { (int32_t)std::floor(p.x * grain + 0.5f), (int32_t)std::floor(p.y * grain), (int32_t)std::floor(p.z * grain + 0.5f) };
}

// The whole plant as the world's voxels, `leaf_grain` to a block: its stems (all, or only what the map doesn't hold),
// leaves and flowers laid in one grid, only its outside drawn. The same plant at every grain: a coarser one's what a
// finer one is from further off.
void Builder::voxels()
{
	Grid grid = gapped(laidOut());
	m_mesh.leaf_grain = grid.grain;
	std::vector<Quad> quads = facesOf(grid);
	// (as facesOf lays them: a cell 1/grain blocks, cell 0's middle at the foot's x and z)
	const float size = 1.f / grid.grain;
	shade::apply(quads, { /*cells*/ grid.cells, /*size*/ size, /*origin*/ { -0.5f * size, 0, -0.5f * size } });
	m_mesh.quads.insert(m_mesh.quads.end(), quads.begin(), quads.end());
}

// The grid with its gaps (Opts::gaps): a leaf cell left out where its hash falls under them, its neighbours' faces
// round it drawn. Only leaves: wood, flowers and fruit stay whole
Builder::Grid Builder::gapped(Grid grid) const
{
	if (opts.gaps <= 0)
		return grid;
	const uint32_t under = (uint32_t)(std::min(opts.gaps, 1.f) * 65535.f);
	Grid out{ grid.grain, {}, {} };
	grid.cells.each([&](const Cell &c, Part part) {
		uint32_t h = (uint32_t)c[0] * 73856093u ^ (uint32_t)c[1] * 19349663u ^ (uint32_t)c[2] * 83492791u;
		h ^= h >> 13;
		h *= 0x5bd1e995u;
		h ^= h >> 15;
		if (part == Part::Leaf && (h & 0xffff) < under)
			return;
		out.lay(c, part, grid.riding.at(c));
	});
	return out;
}

std::vector<Voxel> Builder::cells()
{
	std::vector<Voxel> out;
	const Grid grid = laidOut();
	std::map<Cell, Part> ordered; // (in order: the same each time)
	grid.cells.each([&](const Cell &c, Part part) { ordered.emplace(c, part); });
	for (const auto &[c, part] : ordered)
		out.push_back({ c, part });
	return out;
}

// Its stems, leaves and flowers in one grid of `leaf_grain` to a block. All but the map's wood is laid at a finer
// grain (FINER_BY, at most the finest) and the grid's cells made from it (coarsened): laid straight at a coarse grain, every point a leaf
// reaches filled a whole cell, so each coarser plant stood up to a cell larger all round, and seemed to shrink as it
// came near. The map's wood is laid at the grain asked, every cell it reaches, as the generator cuts it into nodes.
Builder::Grid Builder::laidOut()
{
	Grid grid{ opts.leaf_grain, {}, {} };
	Grid fine{ std::min(FINEST, opts.leaf_grain * FINER_BY), {}, {} };
	const std::vector<Beam> all = beams(g);
	for (size_t i = 0; i < all.size(); i++) {
		const Beam &b = all[i];
		if (opts.wood == Wood::None || (opts.wood == Wood::Thin && solid(b, g.grain)))
			continue;
		// (wood the map holds is the world's, however thin: never left out, or the far view drops trunks that stand)
		const bool kept = solid(b, g.grain);
		layRod(kept ? grid : fine, at(b.from), at(b.to), b.half / 65536.f / g.grain, b.part, (int32_t)i, kept);
		m_mesh.beams++;
	}
	if (!g.leaves.empty() && opts.leaved) {
		std::vector<int> tilts;
		for (const Graph::Leaf &l : g.leaves)
			tilts.push_back(tiltOf(real(l.out)));
		std::map<int, Template> made;
		layLeaves(fine, tilts, made, reference(g.leaves) / 65536.f / g.grain);
		m_mesh.templates = made.size();
	}
	const float raised = g.flower.raised / 65536.f / g.grain, head = std::max(g.flower.head / 65536.f / g.grain, 1.f / 16);
	for (const Graph::Bud &bud : g.buds) {
		const int32_t bone = find.tipOf(bud.axis);
		const F base = at(bud.at), top = base + F{ 0, raised, 0 };
		layRod(fine, base, top, THINNEST, Part::Flesh, bone);
		layRod(fine, top, top + F{ 0, head, 0 }, head * 0.5f, Part::Flower, bone);
	}
	fruits::lay(g, find, { /*grain*/ fine.grain, /*flecked*/ false, /*picked*/ opts.picked }, [&](Cell c, Part part, int32_t bone) { fine.lay(c, part, bone); });
	coarsened(fine, grid);
	return grid;
}

// The fine grid's cells into a coarser one's: a coarse cell filled where enough of a sheet of fine cells (SHEET) crosses
// it (a leaf's a sheet a fine cell thick), not wherever one's in it (an edge grazed filled a whole cell). The fine
// cell's taken by its middle (x and z centred, y from its floor, as the map's cells). A plant too thin for any keeps
// its fullest cell: something's drawn where it stands.
void Builder::coarsened(const Grid &fine, Grid &out) const
{
	const int32_t r = fine.grain / out.grain;
	if (r == 1) {
		fine.cells.each([&](const Cell &c, Part part) { out.lay(c, part, fine.riding.at(c)); });
		return;
	}
	const auto down = [r](int32_t v) { return (v >= 0 ? v : v - r + 1) / r; }; // (floored)
	// a coarse cell's fine cells, each part's: how many, and its lowest's bone (the same whatever order they're met in)
	struct Of
	{
		int count = 0;
		int32_t bone = 0;
		Cell from;
	};
	struct Tally
	{
		int count = 0;
		std::array<Of, (size_t)Part::Count> of;
		// The part it shows: what most of it is, each fine cell counted for what it shows for (PartInfo::shows), then
		// the highest ranked, then the lowest fine cell's
		Part shown() const
		{
			size_t best = 0;
			for (size_t p = 1; p < of.size(); p++) {
				const int a = of[p].count * info((Part)p).shows, b = of[best].count * info((Part)best).shows;
				if (of[p].count && (a > b || (a == b && (info((Part)p).rank > info((Part)best).rank ||
						(info((Part)p).rank == info((Part)best).rank && of[p].from < of[best].from)))))
					best = p;
			}
			return (Part)best;
		}
		int32_t bone() const { return of[(size_t)shown()].bone; }
	};
	CellMap<Tally> tally;
	fine.cells.each([&](const Cell &c, Part part) {
		const Cell to{ down(c[0] + r / 2), down(c[1]), down(c[2] + r / 2) };
		Tally &t = *tally.try_emplace(to, Tally{}).first;
		t.count++;
		Of &of = t.of[(size_t)part];
		if (of.count++ == 0 || c < of.from) {
			of.bone = fine.riding.at(c);
			of.from = c;
		}
	});
	const int least = std::max(1, (int)std::lround(r * r * SHEET));
	std::optional<std::pair<Cell, Tally>> fullest;
	bool any = false;
	tally.each([&](const Cell &cell, const Tally &t) {
		if (!fullest || t.count > fullest->second.count ||
				(t.count == fullest->second.count && cell < fullest->first)) // (ties: the same each time)
			fullest = std::make_pair(cell, t);
		if (t.count >= least) {
			out.lay(cell, t.shown(), t.bone());
			any = true;
		}
	});
	if (!any && fullest)
		out.lay(fullest->first, fullest->second.shown(), fullest->second.bone());
}

void Builder::flowers()
{
	const float raised = g.flower.raised / 65536.f / g.grain, head = std::max(g.flower.head / 65536.f / g.grain, 1.f / 16);
	for (const Graph::Bud &bud : g.buds) {
		m_bone = find.tipOf(bud.axis);
		const F base = at(bud.at), top = base + F{ 0, raised, 0 };
		if (raised > 0)
			box(base, top, { 1, 0, 0 }, { 0, 0, 1 }, THINNEST, Part::Flesh);
		box(top, top + F{ 0, head, 0 }, { 1, 0, 0 }, { 0, 0, 1 }, head * 0.5f, Part::Flower);
	}
}

// A leaf `size` blocks long laid in `grain` voxels to a block at a tilt: its cells, and their open faces.
Template Builder::laid(int tilt, float size, int32_t grain) const
{
	const float pitch = ((float)tilt / (TILTS - 1) - 0.5f) * 3.14159265f;
	const V out{ (fix)std::lround(std::cos(pitch) * 65536), (fix)std::lround(std::sin(pitch) * 65536), 0 };
	Template t;
	for (const leaf::Cell &c : leaf::cells(g.leaf, { 0, 0, 0 }, out, (fix)std::lround(size * grain * 65536))) {
		const Cell at{ terragen::roundInt(c.at.x), terragen::roundInt(c.at.y), terragen::roundInt(c.at.z) };
		const auto found = t.cells.find(at);
		if (found == t.cells.end() || info(c.part).rank > info(found->second).rank)
			t.cells[at] = c.part;
	}
	static const shell::Riding NONE; // (a template's quads ride the leaf's bone, set when it's placed)
	shell::Cells cells;
	for (const auto &[c, part] : t.cells)
		cells.try_emplace(c, part);
	t.quads = shell::faces({ /*cells*/ cells, /*riding*/ NONE, /*size*/ 1, /*origin*/ { -0.5f, -0.5f, -0.5f } }, shell::Fill::Inside);
	return t;
}

// Cubes of `size` at each cell (its low corner at cell · size + origin), and their faces where no cell is beside them.
F normalised(F a)
{
	const float len = std::sqrt(dot(a, a));
	return len > 1e-6f ? a * (1 / len) : F{ 0, 1, 0 };
}

// Which template a leaf takes: its way's tilt, in TILTS steps.
int tiltOf(F way)
{
	const float pitch = std::asin(std::clamp(way.y, -1.f, 1.f));
	return std::clamp((int)std::lround((pitch / 3.14159265f + 0.5f) * (TILTS - 1)), 0, TILTS - 1);
}

// The leaves' middling length: their template's, each scaled from it.
// The coarsest of GRAINS that keeps a leaf `size` blocks long at least LEAF_VOXELS voxels (the finest, if none does).
int32_t finest(float size)
{
	int32_t keeps = GRAINS[0];
	for (const int32_t grain : GRAINS)
		if (size * grain >= LEAF_VOXELS)
			keeps = grain;
	return keeps;
}

fix reference(const std::vector<Graph::Leaf> &leaves)
{
	std::vector<fix> sizes;
	for (const Graph::Leaf &l : leaves)
		sizes.push_back(l.size);
	std::nth_element(sizes.begin(), sizes.begin() + sizes.size() / 2, sizes.end());
	return std::max<fix>(sizes[sizes.size() / 2], 1);
}

} // namespace

} // namespace flora::mesh
