// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/sim/water/scan.h"
#include "src/client/world/sim/water/grid.h"
#include "src/engine/render/map/clientmap.h"
#include "library/universe/matter/fill/fill.h"
#include "library/universe/form/shape/shape.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/shapes_down.h"
#include <algorithm>
#include <cmath>

namespace liquids {

namespace {
const int ABOVE = 8, BELOW = 24;       // nodes over and under the grid's height it looks for water and ground
const s64 SCAN_US = 1000;              // looking a frame, at most
} // namespace

Scan::Scan(Opts o) : m_ndef(o.ndef), m_grid(o.grid) {}

std::optional<Scan::Ask> Scan::ask(const std::unordered_set<v3s16> &blocks, const std::unordered_set<v3s16> &changed,
		ClientMap &map, const HeldWater &held)
{
	Grid &g = m_grid;
	// (placed by the water's thread, after the first frame: till then it has no tiles. Every tile's looked at once
	// it's placed, so nothing marked meanwhile is missed)
	if (!g.placed)
		return std::nullopt;
	const int per = g.per();
	// the tiles a block lies over, found, not looked for (every tile for
	// every block changed was thousands a frame as blocks came in)
	const auto tilesOver = [&](int from, int origin) {
		const int lo = std::max(0, (int)std::floor((float)(from - origin) / per));
		const int hi = std::min(g.tiles, (int)std::ceil((float)(from + MAP_BLOCKSIZE - origin) / per));
		return std::pair<int, int>(lo, hi);
	};
	for (v3s16 bp : blocks) {
		const auto [z_lo, z_hi] = tilesOver(bp.Z * MAP_BLOCKSIZE, g.origin.Z);
		const auto [x_lo, x_hi] = tilesOver(bp.X * MAP_BLOCKSIZE, g.origin.X);
		for (int tz = z_lo; tz < z_hi; tz++)
			for (int tx = x_lo; tx < x_hi; tx++) {
				// a dry tile's ground is only needed when water comes (sprint 85:
				// ground churned by piles rescanned every dry tile round it)
				Tile &k = g.tile[tz * g.tiles + tx];
				const bool dry = !k.wet && !k.awake && !k.easing && !changed.count(bp);
				if (dry && k.known)
					k.stale = true;
				else
					k.scanned = false;
			}
	}
	// so many a frame, nearest first: the rest wait for the next
	Ask out;
	for (int t : g.nearest) {
		if ((int)out.tiles.size() >= g.scans)
			break;
		if (!g.tile[t].scanned)
			out.tiles.push_back(t);
	}
	if (out.tiles.empty())
		return std::nullopt;
	// the blocks under them, and a block round (a river beside, the ground's smoothing reads its neighbours)
	v3s16 lo(S16_MAX, S16_MAX, S16_MAX), hi(S16_MIN, S16_MIN, S16_MIN);
	for (int t : out.tiles) {
		const int tx = t % g.tiles, tz = t / g.tiles;
		for (const v3s16 corner : { v3s16(s16(g.origin.X + tx * per), s16(g.origin.Y - BELOW), s16(g.origin.Z + tz * per)),
					 v3s16(s16(g.origin.X + tx * per + per - 1), s16(g.origin.Y + ABOVE), s16(g.origin.Z + tz * per + per - 1)) }) {
			const v3s16 b = getNodeBlockPos(corner);
			lo = v3s16(std::min(lo.X, b.X), std::min(lo.Y, b.Y), std::min(lo.Z, b.Z));
			hi = v3s16(std::max(hi.X, b.X), std::max(hi.Y, b.Y), std::max(hi.Z, b.Z));
		}
	}
	out.region = std::make_unique<Region>(Region::Opts{ /*map*/ map, /*held*/ held, /*low*/ lo - v3s16(1, 1, 1),
			/*high*/ hi + v3s16(1, 1, 1) });
	return out;
}

Scan::Handover Scan::look(Ask &ask, const Frame &f, s64 since)
{
	Handover handover;
	Frame here = f;
	here.held = ask.region->held(/*wait*/ false); // (the rivers it holds: the main thread's change meanwhile)
	for (int t : ask.tiles) {
		if (micros() - since > SCAN_US)
			break; // (not looked at: still marked, asked again)
		if (!m_grid.tile[t].scanned)
			tile(t, *ask.region, here, handover);
	}
	return handover;
}

// A tile looked at, whole: what it found is kept only if every node in it
// could be read (a tile half looked at owned half its water, and the rest
// was drawn flat in the middle of it, a block high)
void Scan::tile(int t, Region &map, const Frame &f, Handover &handover)
{
	Grid &g = m_grid;
	Tile &tile = g.tile[t];
	const int tx = t % g.tiles, tz = t / g.tiles, per = g.per();
	const s16 hi = s16(g.origin.Y + ABOVE), lo = s16(g.origin.Y - BELOW);
	std::vector<Found> found(size_t(per) * per);
	for (int nz = 0; nz < per; nz++) {
		for (int nx = 0; nx < per; nx++) {
			std::optional<Found> n = node(v3s16(s16(g.origin.X + tx * per + nx), 0, s16(g.origin.Z + tz * per + nz)), hi, lo, map, f);
			if (!n) {
				tile.scanned = true; // not here yet: looked at again when its block comes (it's in the changed blocks then)
				return;
			}
			found[nz * per + nx] = *n;
		}
	}

	const bool fresh = !tile.known;
	bool changed = fresh;
	for (int nz = 0; nz < per; nz++)
		for (int nx = 0; nx < per; nx++) {
			const Found &n = found[nz * per + nx];
			const int at = (tz * per + nz) * g.nodes + tx * per + nx;
			std::optional<v3s16> &kept = g.tops[at];
			if (kept != n.top) {
				if (kept)
					handover.let_go.push_back(getNodeBlockPos(*kept));
				if (n.top)
					handover.taken.push_back(getNodeBlockPos(*n.top));
			}
			kept = n.top;
			changed = changed || g.targets[at] != n.target || g.kinds[at] != n.kind || g.flows[at] != n.flow;
			g.targets[at] = n.target;
			g.kinds[at] = n.kind;
			g.flows[at] = n.flow;
			if (n.coloured && !tile.coloured)
				tile.r = n.r, tile.g = n.g, tile.b = n.b, tile.coloured = true;
			for (int iz = 0; iz < g.res; iz++)
				for (int ix = 0; ix < g.res; ix++) {
					const int c = (tz * 16 + nz * g.res + iz) * g.cols + tx * 16 + nx * g.res + ix;
					const s32 floor = n.floor[iz * g.res + ix];
					if (floor == g.floor[c])
						continue;
					changed = true;
					// a dry column's level lies on its ground (its water, when it comes, rises from it);
					// a wet one's stays where it stands, the ground moved under it
					const bool was_wet = g.wet(c);
					g.floor[c] = floor;
					if (floor == NONE || !was_wet || g.level[c] < floor) {
						g.level[c] = floor == NONE ? 0.0f : float(floor);
						g.eta[c] = 0;
						g.out[c] = {};
					}
				}
		}
	tile.known = true;
	tile.scanned = true;
	if (fresh)
		tile.snap = true;
	// its columns' targets come from its nodes' and its neighbours' (corners): all of them found again
	if (changed)
		for (int dz = -1; dz <= 1; dz++)
			for (int dx = -1; dx <= 1; dx++) {
				const int nx = tx + dx, nz = tz + dz;
				if (nx >= 0 && nx < g.tiles && nz >= 0 && nz < g.tiles && g.tile[nz * g.tiles + nx].known)
					g.tile[nz * g.tiles + nx].retarget = true;
			}
	tile.retarget = true;
}

// A node's column looked down: the highest liquid in reach (the sea's top, a
// river's or lake's held level with its rise, a fill), and the ground under
// each of its columns
std::optional<Scan::Found> Scan::node(v3s16 at, s16 hi, s16 lo, Region &map, const Frame &f) const
{
	Found out;
	struct Node
	{
		enum { OPEN, SOLID, SHAPED } kind;
		std::optional<shape::Shape> shape;
	};
	const s16 x = at.X, z = at.Z;
	std::vector<Node> nodes;
	float surface = 0; // world sixteenths
	s16 bottom = lo;   // where looking stopped: an unloaded block under water is its bottom
	ShapesDownOf<Region> shapes({ /*map*/ map, /*top*/ v3s16(x, hi, z) });
	for (s16 y = hi; y >= lo; y--) {
		const v3s16 p(x, y, z);
		const MapNode n = map.getNode(p);
		if (n.getContent() == CONTENT_IGNORE) {
			if (!out.top)
				return std::nullopt;
			bottom = y + 1;
			break;
		}
		const ContentFeatures &cf = m_ndef.get(n);
		Node node{ Node::OPEN, shapes.next() };
		if (node.shape)
			node.kind = Node::SHAPED;
		else if (cf.walkable && cf.param_type_2 != CPT2_LEVELED)
			node.kind = Node::SOLID;
		if (!out.top) {
			const fill::Fill *fill = map.getFill(p);
			if (cf.drawtype == NDT_LIQUID && itemgroup_get(cf.groups, "liquid_layer")) {
				// full water: a river's or lake's held at its own level (sprint 115), the
				// sea's at or under its level; otherwise (blocks of water placed) it's water like a fill's
				const bool held = n.getParam2() & fill::HELD;
				surface = held ? f.held.top(n.getParam2(), p) : y * 16.0f + 16;
				out.kind = held ? Kind::Lake : f.sea && y <= *f.sea ? Kind::Sea : Kind::Fill;
				if (held && f.held.rivers) {
					auto r = f.held.rivers->find(getNodeBlockPos(p));
					if (r != f.held.rivers->end() && r->second.speed > 0 && (r->second.way[0] != 0 || r->second.way[1] != 0)) {
						out.kind = Kind::River;
						out.flow = { r->second.way[0] * r->second.speed, r->second.way[1] * r->second.speed };
					}
				}
				out.top = p;
				out.r = cf.color.getRed(), out.g = cf.color.getGreen(), out.b = cf.color.getBlue();
				out.coloured = true;
			} else if (fill && fill->amount > 0) {
				surface = y * 16 + 16 * fill::Room::of(node.shape ? &*node.shape : nullptr).surface(fill->amount / 255.0f);
				out.kind = Kind::Fill;
				out.top = p;
				out.r = fill->r, out.g = fill->g, out.b = fill->b;
				out.coloured = true;
			}
		}
		const bool ground = node.kind == Node::SOLID;
		nodes.push_back(std::move(node));
		if (ground && !out.top)
			break; // ground: no water of ours under it
	}
	// a river's water over a bank's or a bed's smoothed ground beside its own (sprint 134): in the open
	// sixteenths of a node the map holds none in, at its field (a column not known yet: looked at again
	// when it is, RiverSurface::takeLearnt)
	if (!out.top && f.held.surface)
		if (const std::optional<v3s16> under = riverBeside(x, z, map, f, out)) {
			const std::optional<float> own = f.held.surface->known(x, z, f.held.rises).surface;
			surface = own ? *own : *besideSurface(*f.held.surface, f.held.rises, x, z, /*wait*/ false);
			out.top = *under;
			out.kind = Kind::River;
			if (f.held.rivers) {
				auto r = f.held.rivers->find(getNodeBlockPos(*under));
				if (r != f.held.rivers->end())
					out.flow = { r->second.way[0] * r->second.speed, r->second.way[1] * r->second.speed };
			}
		}
	out.target = out.top ? s32(std::lround(surface)) : NONE;
	const int res = m_grid.res;
	for (int iz = 0; iz < res; iz++)
		for (int ix = 0; ix < res; ix++) {
			// the sixteenth at the column's middle
			const int sx = ix * 16 / res + 8 / res, sz = iz * 16 / res + 8 / res;
			s32 floor = NONE;
			for (size_t i = 0; i < nodes.size() && floor == NONE; i++) {
				const s32 y = hi - s32(i);
				if (nodes[i].kind == Node::SOLID)
					floor = (y + 1) * 16;
				else if (nodes[i].kind == Node::SHAPED)
					for (int l = 15; l >= 0; l--)
						if (nodes[i].shape->has(v3s16(sx, l, sz))) {
							floor = y * 16 + l + 1;
							break;
						}
			}
			if (floor == NONE && out.top)
				floor = bottom * 16; // deep water: as far down as it looks is its bottom
			out.floor[iz * res + ix] = floor;
		}
	return out;
}

// The node a river's surface lies in over a column with no water of the map's,
// where it's beside the river's own water (the node or one under it, round it)
std::optional<v3s16> Scan::riverBeside(s16 x, s16 z, Region &map, const Frame &f, Found &out) const
{
	std::optional<float> eta = f.held.surface->known(x, z, f.held.rises).surface;
	if (!eta)
		eta = besideSurface(*f.held.surface, f.held.rises, x, z, /*wait*/ false);
	if (!eta)
		return std::nullopt;
	const v3s16 p(x, (s16)std::floor((*eta - 1e-3f) / 16), z);
	for (s16 dy = 0; dy >= -1; dy--)
		for (s16 dz = -1; dz <= 1; dz++)
			for (s16 dx = -1; dx <= 1; dx++) {
				const MapNode n = map.getNode(p + v3s16(dx, dy, dz));
				const ContentFeatures &cf = m_ndef.get(n);
				if (n.getContent() != CONTENT_IGNORE && cf.drawtype == NDT_LIQUID && (n.getParam2() & fill::HELD) &&
						!(n.getParam2() & fill::LAKE)) {
					// (its colour its river's: a tile of only a bank's columns had none, and was drawn black)
					out.r = cf.color.getRed(), out.g = cf.color.getGreen(), out.b = cf.color.getBlue();
					out.coloured = true;
					return p;
				}
			}
	return std::nullopt;
}

} // namespace liquids
