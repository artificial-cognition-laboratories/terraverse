// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/sim/water/faces.h"
#include "src/client/world/sim/water/snapshot.h"
#include "src/client/views/game/water/liquidlook.h"
#include "library/matter/fill/fill.h"
#include "library/geometry/shape/shape.h"
#include "src/shared/game/content/nodedef.h"
#include "src/shared/map/block/mapblock.h"
#include <algorithm>
#include <cmath>

namespace liquids {

namespace {
const u8 ALPHA = u8(look::ALPHA * 255 + 0.5f);
void side(scene::SMeshBuffer *mesh, v3f o, v3s16 d, float from, float to, video::SColor colour);
} // namespace

Faces::Faces(Opts o) : m_ndef(o.ndef) {}

void Faces::build(const Block &b, Snapshot &map) const
{
	sea(b, map);
	rivers(b, map);
	fills(b, map);
}

// The sea and lakes: tops alike along x in one quad; sides as looked at. A
// lake's top slopes through its corners' heights (held::corners, as the grid's
// columns stand), with no side against the lake beside it. A river's nodes
// are none of its: its surface is drawn by column (rivers()).
void Faces::sea(const Block &b, Snapshot &map) const
{
	scene::SMeshBuffer *mesh = b.mesh;
	const v3s16 base = b.blockpos * MAP_BLOCKSIZE;
	const u32 daynight = b.daynight;
	for (s16 z = 0; z < MAP_BLOCKSIZE; z++)
		for (s16 y = 0; y < MAP_BLOCKSIZE; y++)
			for (s16 x = 0; x < MAP_BLOCKSIZE;) {
				auto it = b.nodes.find(keys::of(v3s16(x, y, z)));
				const v3s16 p = base + v3s16(x, y, z);
				if (it == b.nodes.end() || !it->second.sea || map.owns(p)) {
					x++;
					continue;
				}
				const Shown &s = it->second;
				if (s.held && !(map.getNode(p).getParam2() & fill::LAKE)) {
					x++;
					continue;
				}
				const float shade = light::shade(map, m_ndef, p, daynight);
				const v3f o(x - 0.5f, y - 0.5f, z - 0.5f);
				const video::SColor colour = light::tint(s.r, s.g, s.b, shade, 0.85f, false);
				const video::SColor top = light::tint(s.r, s.g, s.b, shade, 0.65f, true, u8(ALPHA + 60));
				if (s.held && s.top) {
					lakeTop(b, map, p, o, s, colour, top);
					x++;
					continue;
				}
				const float height = s.level;
				for (int i = 0; i < 4; i++)
					if (s.from[i] >= 0 && s.from[i] < height * 16 && !map.owns(p + SIDES[i]))
						side(mesh, o, SIDES[i], o.Y + s.from[i] / 16.0f, o.Y + height, colour);
				s16 end = x + 1;
				if (s.top) {
					// the run of tops lit alike beside it, at its height
					while (end < MAP_BLOCKSIZE) {
						auto next = b.nodes.find(keys::of(v3s16(end, y, z)));
						const v3s16 q = base + v3s16(end, y, z);
						if (next == b.nodes.end() || !next->second.sea || !next->second.top || next->second.level != s.level ||
								next->second.held || map.owns(q) || light::shade(map, m_ndef, q, daynight) != shade)
							break;
						end++;
					}
					const float h = o.Y + height;
					quads::into(mesh, v3f(o.X, h, o.Z), v3f(o.X, h, o.Z + 1), v3f(o.X + (end - x), h, o.Z + 1),
							v3f(o.X + (end - x), h, o.Z), v3f(0, 1, 0), top);
				}
				x = end;
			}
}

// A lake's top node: its surface through its corners, and its sides where
// what's beside isn't its lake (a bank's open air)
void Faces::lakeTop(const Block &b, Snapshot &map, v3s16 p, v3f o, const Shown &s, video::SColor colour, video::SColor top) const
{
	held::Around around;
	for (int dz = -1; dz <= 1; dz++)
		for (int dx = -1; dx <= 1; dx++)
			around[dz + 1][dx + 1] = held::levelAt(map, m_ndef, map.held(), p + v3s16(dx, 0, dz));
	scene::SMeshBuffer *mesh = b.mesh;
	const s32 own = around[1][1];
	if (own == NONE)
		return; // (not its column's top after all)
	const std::array<float, 4> c = held::corners(around);
	// node-local heights: the node's foot is p.Y * 16 world sixteenths
	auto h = [&](int k) { return o.Y + (c[k] - p.Y * 16) / 16.0f; };
	quads::into(mesh, v3f(o.X, h(0), o.Z), v3f(o.X, h(2), o.Z + 1), v3f(o.X + 1, h(3), o.Z + 1), v3f(o.X + 1, h(1), o.Z),
			v3f(0, 1, 0), top);
	// each side's two corners, as SIDES runs: +x (1, 3), −x (0, 2), +z (2, 3), −z (0, 1)
	static const int EDGE[4][2] = { { 1, 3 }, { 0, 2 }, { 2, 3 }, { 0, 1 } };
	for (int i = 0; i < 4; i++) {
		const v3s16 n = p + SIDES[i];
		const s32 there = around[1 + SIDES[i].Z][1 + SIDES[i].X];
		if (s.from[i] < 0 || map.owns(n) || (there != NONE && std::abs(there - own) <= 16))
			continue; // against ground, the grid's, or its own lake: no side
		const float from = o.Y + s.from[i] / 16.0f, a = h(EDGE[i][0]), d = h(EDGE[i][1]);
		const v3f nv(SIDES[i].X, 0, SIDES[i].Z);
		// the side's foot along the edge, under its two corners' tops
		auto at = [&](int k) {
			return v3f(o.X + ((k & 1) ? 1 : 0), 0, o.Z + ((k >> 1) ? 1 : 0));
		};
		const v3f e0 = at(EDGE[i][0]), e1 = at(EDGE[i][1]);
		quads::into(mesh, v3f(e0.X, from, e0.Z), v3f(e0.X, a, e0.Z), v3f(e1.X, d, e1.Z), v3f(e1.X, from, e1.Z), nv, colour);
	}
}

// A river by column (sprint 134): its surface at its field, over the open
// sixteenths of whatever node it lies in (its own water's, or a bank's or a
// bed's smoothed ground beside it, which the nodes held never fill), sloped
// through its corners (held::corners of the columns round it) and with sides
// only where it falls past the column beside (a fall's step)
void Faces::rivers(const Block &b, Snapshot &map) const
{
	const HeldWater held = map.held();
	if (!held.surface)
		return;
	scene::SMeshBuffer *mesh = b.mesh;
	const v3s16 base = b.blockpos * MAP_BLOCKSIZE;
	const auto surfaceAt = [&](s16 x, s16 z) { return held.surface->at(x, z, held.rises); };
	for (s16 z = 0; z < MAP_BLOCKSIZE; z++)
		for (s16 x = 0; x < MAP_BLOCKSIZE; x++) {
			const s16 wx = base.X + x, wz = base.Z + z;
			const std::optional<Over> over = riverOver(map, wx, wz);
			if (!over || over->node.Y < base.Y || over->node.Y >= base.Y + MAP_BLOCKSIZE)
				continue;
			const v3s16 p = over->node;
			const s16 ny = p.Y;
			const std::optional<float> eta = over->eta;
			const std::optional<v3s16> water = over->water;
			if (map.owns(p))
				continue;
			// what it's over in its node: open, its water, or ground shaped at sixteenths
			const MapNode n = map.getNode(p);
			const ContentFeatures &f = m_ndef.get(n);
			const std::optional<shape::Shape> &solid = f.drawtype == NDT_LIQUID ? std::nullopt : map.solidShape(p);
			if (!solid && f.drawtype != NDT_LIQUID && f.walkable && f.param_type_2 != CPT2_LEVELED)
				continue; // a whole block of ground stands over it
			const ContentFeatures &wf = m_ndef.get(map.getNode(*water));
			const float shade = light::shade(map, m_ndef, p, b.daynight);
			const video::SColor top = light::tint(wf.color.getRed(), wf.color.getGreen(), wf.color.getBlue(), shade, 0.65f,
					true, u8(ALPHA + 60));
			const video::SColor colour = light::tint(wf.color.getRed(), wf.color.getGreen(), wf.color.getBlue(), shade, 0.85f, false);
			held::Around around;
			for (int dz = -1; dz <= 1; dz++)
				for (int dx = -1; dx <= 1; dx++) {
					const std::optional<float> e = dx || dz ? surfaceAt(wx + dx, wz + dz) : eta;
					around[dz + 1][dx + 1] = e ? (s32)std::lround(*e) : NONE;
				}
			const std::array<float, 4> c = held::corners(around);
			const v3f o(x - 0.5f, ny - base.Y - 0.5f, z - 0.5f);
			const auto h = [&](float fx, float fz) { return o.Y + (held::at(c, fx, fz) - ny * 16) / 16.0f; };
			if (!solid) {
				quads::into(mesh, v3f(o.X, h(0, 0), o.Z), v3f(o.X, h(0, 1), o.Z + 1), v3f(o.X + 1, h(1, 1), o.Z + 1),
						v3f(o.X + 1, h(1, 0), o.Z), v3f(0, 1, 0), top);
			} else {
				// over the sixteenths open in the layer it stands in, in runs along x
				const int layer = std::clamp((int)std::ceil(*eta - ny * 16) - 1, 0, 15);
				for (int sz = 0; sz < 16; sz++)
					for (int sx = 0; sx < 16;) {
						if (solid->has(v3s16(sx, layer, sz))) {
							sx++;
							continue;
						}
						int end = sx;
						while (end < 16 && !solid->has(v3s16(end, layer, sz)))
							end++;
						const float x0 = sx / 16.0f, x1 = end / 16.0f, z0 = sz / 16.0f, z1 = (sz + 1) / 16.0f;
						quads::into(mesh, v3f(o.X + x0, h(x0, z0), o.Z + z0), v3f(o.X + x0, h(x0, z1), o.Z + z1),
								v3f(o.X + x1, h(x1, z1), o.Z + z1), v3f(o.X + x1, h(x1, z0), o.Z + z0), v3f(0, 1, 0), top);
						sx = end;
					}
			}
			// a fall: its side down to the water past it, where that's more than a block lower
			static const int EDGE[4][2] = { { 1, 3 }, { 0, 2 }, { 2, 3 }, { 0, 1 } };
			for (int i = 0; i < 4; i++) {
				const s32 there = around[1 + SIDES[i].Z][1 + SIDES[i].X];
				if (there == NONE || around[1][1] - there <= 16)
					continue;
				const auto at = [&](int k) { return v3f(o.X + (k & 1), 0, o.Z + (k >> 1)); };
				const v3f e0 = at(EDGE[i][0]), e1 = at(EDGE[i][1]);
				const float from = o.Y + (there - ny * 16) / 16.0f;
				const float a = o.Y + (c[EDGE[i][0]] - ny * 16) / 16.0f, d = o.Y + (c[EDGE[i][1]] - ny * 16) / 16.0f;
				quads::into(mesh, v3f(e0.X, from, e0.Z), v3f(e0.X, a, e0.Z), v3f(e1.X, d, e1.Z), v3f(e1.X, from, e1.Z),
						v3f(SIDES[i].X, 0, SIDES[i].Z), colour);
			}
		}
}

// Where a river's surface stands over a column: the node it lies in (a surface on a node's top is that
// node's), when that's its river's (its own water, or beside or over it: a bank's, a bed's; a hollow
// further off is dry). A stream's banks have no surface of their own: its water's beside them.
std::optional<Faces::Over> Faces::riverOver(Snapshot &map, s16 x, s16 z) const
{
	const HeldWater held = map.held();
	if (!held.surface)
		return std::nullopt;
	std::optional<float> eta = held.surface->at(x, z, held.rises);
	if (!eta)
		eta = besideSurface(*held.surface, held.rises, x, z);
	if (!eta)
		return std::nullopt;
	const v3s16 p(x, (s16)std::floor((*eta - 1e-3f) / 16), z);
	for (s16 dy = 0; dy >= -1; dy--)
		for (s16 dz = -1; dz <= 1; dz++)
			for (s16 dx = -1; dx <= 1; dx++) {
				const v3s16 q = p + v3s16(dx, dy, dz);
				const MapNode n = map.getNode(q);
				if (n.getContent() != CONTENT_IGNORE && m_ndef.get(n).drawtype == NDT_LIQUID && (n.getParam2() & fill::HELD) &&
						!(n.getParam2() & fill::LAKE))
					return Over{ p, *eta, q };
			}
	return std::nullopt;
}

// Fills the grid doesn't draw: a top over the open sixteenths of the layer it
// stands in, and sides where it stands above what's beside it (open air, a lower fill)
void Faces::fills(const Block &b, Snapshot &map) const
{
	scene::SMeshBuffer *mesh = b.mesh;
	const v3s16 base = b.blockpos * MAP_BLOCKSIZE;
	const u32 daynight = b.daynight;
	for (const auto &[k, s] : b.nodes) {
		if (s.sea || s.level <= 0)
			continue;
		const v3s16 rel = keys::rel(k);
		const v3s16 p = base + rel;
		if (map.owns(p))
			continue;
		// a river's water poured into a bank's or a bed's node (the matter's): its surface is drawn (rivers())
		if (const std::optional<Over> over = riverOver(map, p.X, p.Z); over && over->node.Y >= p.Y)
			continue;
		const float shade = light::shade(map, m_ndef, p, daynight);
		const v3f o(rel.X - 0.5f, rel.Y - 0.5f, rel.Z - 0.5f);
		const float above = besideLevel(map, m_ndef, p + v3s16(0, 1, 0));
		const bool underneath = above >= 0 && above <= 1;
		const std::optional<shape::Shape> &solid = map.solidShape(p); // cut, or smoothed ground
		const shape::Shape *cut = solid ? &*solid : nullptr;
		const float h = fill::Room::of(cut).surface(s.level);
		if (h <= 0)
			continue;
		// as deep as the grid reckons it (so they meet in one colour)
		const float below = besideLevel(map, m_ndef, p - v3s16(0, 1, 0));
		const float deep = std::min(1.0f, h + (below >= 0.999f && below <= 1 ? 1 : 0)); // over liquid, not ground
		const video::SColor top_colour = light::tint(s.r, s.g, s.b, shade, 1 - 0.35f * deep, true, u8(ALPHA + 60 * deep));
		const video::SColor colour = light::tint(s.r, s.g, s.b, shade, 0.85f, false);
		const float top = o.Y + h;
		if (!(h >= 0.999f && underneath)) {
			if (!cut) {
				quads::into(mesh, v3f(o.X, top, o.Z), v3f(o.X, top, o.Z + 1), v3f(o.X + 1, top, o.Z + 1), v3f(o.X + 1, top, o.Z),
						v3f(0, 1, 0), top_colour);
			} else {
				const int layer = std::clamp(int(std::ceil(h * 16)) - 1, 0, 15);
				for (int z = 0; z < 16; z++)
					for (int x = 0; x < 16;) {
						if (cut->has(v3s16(x, layer, z))) {
							x++;
							continue;
						}
						int end = x;
						while (end < 16 && !cut->has(v3s16(end, layer, z)))
							end++;
						const float x0 = o.X + x / 16.0f, x1 = o.X + end / 16.0f;
						const float z0 = o.Z + z / 16.0f, z1 = o.Z + (z + 1) / 16.0f;
						quads::into(mesh, v3f(x0, top, z0), v3f(x0, top, z1), v3f(x1, top, z1), v3f(x1, top, z0), v3f(0, 1, 0),
								top_colour);
						x = end;
					}
			}
		}
		for (const v3s16 &d : SIDES) {
			const v3s16 n = p + d;
			if (map.owns(n))
				continue;
			const float there = besideLevel(map, m_ndef, n);
			if (there >= 2 || there >= h || (there < 0 && map.solidShape(n)))
				continue;
			side(mesh, o, d, o.Y + std::max(0.0f, there), top, colour);
		}
	}
}

namespace {

// A side's quad: facing d, from `from` up to `to`, on the node whose low corner is o
void side(scene::SMeshBuffer *mesh, v3f o, v3s16 d, float from, float to, video::SColor colour)
{
	const v3f nv(d.X, 0, d.Z);
	if (d.X) {
		const float x = d.X > 0 ? o.X + 1 : o.X;
		quads::into(mesh, v3f(x, from, o.Z), v3f(x, to, o.Z), v3f(x, to, o.Z + 1), v3f(x, from, o.Z + 1), nv, colour);
	} else {
		const float z = d.Z > 0 ? o.Z + 1 : o.Z;
		quads::into(mesh, v3f(o.X, from, z), v3f(o.X, to, z), v3f(o.X + 1, to, z), v3f(o.X + 1, from, z), nv, colour);
	}
}

} // namespace

} // namespace liquids
