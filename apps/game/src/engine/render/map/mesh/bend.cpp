// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/render/map/mesh/bend.h"

#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "src/engine/render/map/mesh/collector.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace {
void clipToTerritory(MeshCollector &collector, const planet::Atlas &atlas, v3s16 low);

// Where a block's mesh goes on the planet, read off a lattice of its node corners: each found
// exactly (Atlas::onPlanet), what's between them trilinearly. Within a block the chart bends a
// node by a few millionths of one, far under a sixteenth. What's on its faces is bent exactly, so
// it meets whatever's across. A dense block (a slope in sixteenths: 150 000 vertices)
// bends in a few thousand exact calls, not one a vertex.
class Lattice
{
public:
	struct Opts
	{
		const planet::Atlas &atlas;
		const planet::Atlas::BlockChart &chart;
		v3s16 low;           // the block's lowest node
		v3s16 from, to;      // the corners spanned (node coordinates from low, a corner k at k - 0.5)
	};
	explicit Lattice(const Opts &o);
	// Where storage point s (nodes from low) lies on the planet, from the block's middle.
	v3f at(v3f s) const;
	// How many corners it's read off: a sparse mesh is bent exactly, cheaper.
	static size_t corners(v3s16 from, v3s16 to);

private:
	v3s16 m_from, m_size;
	std::vector<v3f> m_points;
	const v3f &point(s32 x, s32 y, s32 z) const { return m_points[((size_t)z * m_size.Y + y) * m_size.X + x]; }
};
} // namespace

void bendOntoAtlas(MeshCollector &collector, const planet::Atlas &atlas, v3s16 blockpos)
{
	const std::optional<planet::Atlas::BlockChart> chart = atlas.blockChart({ blockpos.X, blockpos.Y, blockpos.Z });
	if (!chart)
		return;
	const v3s16 low = blockpos * MAP_BLOCKSIZE;
	const double middle = MAP_BLOCKSIZE / 2 - 0.5;
	const auto axes = atlas.frame(chart->cell, { low.X + middle, low.Y + middle, low.Z + middle })->axes;
	clipToTerritory(collector, atlas, low);
	// what the vertices span, to the corners round them
	size_t count = 0;
	v3f lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);
	for (auto &layer : collector.prebuffers)
		for (PreMeshBuffer &buf : layer)
			for (const video::S3DVertex &v : buf.vertices) {
				const v3f s = v.Pos / BS;
				lo = v3f(std::min(lo.X, s.X), std::min(lo.Y, s.Y), std::min(lo.Z, s.Z));
				hi = v3f(std::max(hi.X, s.X), std::max(hi.Y, s.Y), std::max(hi.Z, s.Z));
				count++;
			}
	if (count == 0)
		return;
	const auto corner = [](f32 s, f32 (*round)(f32)) { return (s16)round(s + 0.5f); };
	const v3s16 from(corner(lo.X, std::floor), corner(lo.Y, std::floor), corner(lo.Z, std::floor));
	const v3s16 to(corner(hi.X, std::ceil), corner(hi.Y, std::ceil), corner(hi.Z, std::ceil));
	// on the block's faces (and past them) exactly: what's there meets a neighbour, which may be
	// bent exactly (a seam's, a sparse one), and two blocks meet only where they agree to the bit
	const auto inside = [](v3f s) {
		constexpr f32 LO = -0.5f, HI = MAP_BLOCKSIZE - 0.5f;
		return s.X > LO && s.X < HI && s.Y > LO && s.Y < HI && s.Z > LO && s.Z < HI;
	};
	std::optional<Lattice> lattice;
	// (a seam's block bent exactly: its chart carries on past its grid, not smoothly)
	if (Lattice::corners(from, to) < count && atlas.interior({ blockpos.X, blockpos.Y, blockpos.Z }))
		lattice.emplace(Lattice::Opts{ atlas, *chart, low, from, to });
	f32 radius_sq = 0;
	for (auto &layer : collector.prebuffers)
		for (PreMeshBuffer &buf : layer)
			for (video::S3DVertex &v : buf.vertices) {
				const v3f s = v.Pos / BS;
				if (lattice && inside(s)) {
					v.Pos = lattice->at(s) * BS;
				} else {
					const terragen::Atlas::Vec p = atlas.onPlanet(*chart, low.X + s.X, low.Y + s.Y, low.Z + s.Z);
					v.Pos = v3f(p.x, p.y, p.z) * BS;
				}
				const v3f n = v.Normal; // (its length kept: a small plant's says how high it stands)
				v.Normal = v3f(axes[0].x * n.X + axes[1].x * n.Y + axes[2].x * n.Z,
						axes[0].y * n.X + axes[1].y * n.Y + axes[2].y * n.Z,
						axes[0].z * n.X + axes[1].z * n.Y + axes[2].z * n.Z).normalize() * n.getLength();
				radius_sq = std::max(radius_sq, v.Pos.getLengthSQ());
			}
	collector.m_bounding_radius_sq = radius_sq;
}

namespace {
Lattice::Lattice(const Opts &o) : m_from(o.from), m_size(o.to - o.from + v3s16(1, 1, 1))
{
	m_points.resize((size_t)m_size.X * m_size.Y * m_size.Z);
	for (s32 z = 0; z < m_size.Z; z++)
		for (s32 y = 0; y < m_size.Y; y++)
			for (s32 x = 0; x < m_size.X; x++) {
				const terragen::Atlas::Vec p = o.atlas.onPlanet(o.chart, o.low.X + m_from.X + x - 0.5,
						o.low.Y + m_from.Y + y - 0.5, o.low.Z + m_from.Z + z - 0.5);
				m_points[((size_t)z * m_size.Y + y) * m_size.X + x] = v3f(p.x, p.y, p.z);
			}
}

v3f Lattice::at(v3f s) const
{
	// the cell of corners round s, and how far across it
	const auto cell = [](f32 s, s16 from, s16 size, s32 &i, f32 &f) {
		const f32 k = s + 0.5f - from;
		i = std::clamp((s32)std::floor(k), 0, size - 2);
		f = k - i;
	};
	s32 x, y, z;
	f32 fx, fy, fz;
	cell(s.X, m_from.X, m_size.X, x, fx);
	cell(s.Y, m_from.Y, m_size.Y, y, fy);
	cell(s.Z, m_from.Z, m_size.Z, z, fz);
	const auto lerp = [](const v3f &a, const v3f &b, f32 f) { return a + (b - a) * f; };
	const v3f a = lerp(lerp(point(x, y, z), point(x + 1, y, z), fx), lerp(point(x, y + 1, z), point(x + 1, y + 1, z), fx), fy);
	const v3f b = lerp(lerp(point(x, y, z + 1), point(x + 1, y, z + 1), fx), lerp(point(x, y + 1, z + 1), point(x + 1, y + 1, z + 1), fx), fy);
	return lerp(a, b, fz);
}

size_t Lattice::corners(v3s16 from, v3s16 to)
{
	const v3s16 n = to - from + v3s16(1, 1, 1);
	return (size_t)std::max<s32>(n.X, 2) * std::max<s32>(n.Y, 2) * std::max<s32>(n.Z, 2);
}

/*
	Terraverse: a cut cell (where a grid's territory ends inside it) is drawn
	as the part of it in its territory (planet::Atlas::cut, what collision
	and pointing take too): each of its triangles clipped by the cut's planes,
	so two grids' cut cells meet on one surface. Its cut faces (where they show
	what's across) are drawn by the generator on those planes. Each triangle's
	node is the one its middle is in, a hair back from its face. In storage
	axes, before the mesh is bent.
*/
void clipToTerritory(MeshCollector &collector, const planet::Atlas &atlas, v3s16 low)
{
	if (atlas.interior({ low.X / MAP_BLOCKSIZE, low.Y / MAP_BLOCKSIZE, low.Z / MAP_BLOCKSIZE }))
		return;
	constexpr double ON = 1e-5; // a vertex this near the plane is on it (the cut face's are)
	const planet::Atlas::Cuts &cuts = atlas.cutsIn({ low.X / MAP_BLOCKSIZE, low.Y / MAP_BLOCKSIZE, low.Z / MAP_BLOCKSIZE });
	if (cuts.empty())
		return;
	// the block's cut cells, by their place in it
	std::vector<const planet::Atlas::Cut *> cutAt((size_t)MAP_BLOCKSIZE * MAP_BLOCKSIZE * MAP_BLOCKSIZE, nullptr);
	for (const planet::Atlas::CutCell &c : cuts)
		cutAt[((size_t)(c.node.z - low.Z) * MAP_BLOCKSIZE + (c.node.y - low.Y)) * MAP_BLOCKSIZE + (c.node.x - low.X)] = &c.cut;
	for (auto &layer : collector.prebuffers) {
		// a clipped piece that won't fit its buffer's 16-bit indices goes to
		// one of its own (fine ground and cut blocks fill buffers near full)
		std::vector<PreMeshBuffer> spilled;
		for (PreMeshBuffer &buf : layer) {
			const size_t mine = spilled.size(); // this buffer's spill starts here: its material
			std::vector<u16> kept;
			kept.reserve(buf.indices.size());
			const size_t count = buf.indices.size();
			for (size_t t = 0; t + 2 < count; t += 3) {
				const video::S3DVertex v[3] = { buf.vertices[buf.indices[t]], buf.vertices[buf.indices[t + 1]],
					buf.vertices[buf.indices[t + 2]] };
				const v3f middle = (v[0].Pos + v[1].Pos + v[2].Pos) / (3 * BS) - v[0].Normal * 0.01f;
				const v3s16 at(std::lround(middle.X), std::lround(middle.Y), std::lround(middle.Z));
				const bool in = at.X >= 0 && at.Y >= 0 && at.Z >= 0 && at.X < MAP_BLOCKSIZE && at.Y < MAP_BLOCKSIZE && at.Z < MAP_BLOCKSIZE;
				const planet::Atlas::Cut *cut = in ? cutAt[((size_t)at.Z * MAP_BLOCKSIZE + at.Y) * MAP_BLOCKSIZE + at.X] : nullptr;
				const auto local = [&](const video::S3DVertex &x) { return x.Pos / BS - intToFloat(at, 1); };
				bool all = true, none = false;
				if (cut)
					for (const planet::Atlas::Cut::Plane &plane : cut->planes) {
						int in = 0, out = 0;
						for (const video::S3DVertex &x : v) {
							const v3f d = local(x);
							const double f = plane.at(d.X, d.Y, d.Z);
							in += f >= -ON;
							out += f <= ON;
						}
						all &= in == 3;
						none |= out == 3 && in < 3;
					}
				if (!cut || all) {
					kept.insert(kept.end(), { buf.indices[t], buf.indices[t + 1], buf.indices[t + 2] });
					continue;
				}
				if (none)
					continue; // wholly past an edge
				// Sutherland–Hodgman against each plane in turn
				std::vector<video::S3DVertex> poly(v, v + 3);
				for (const planet::Atlas::Cut::Plane &plane : cut->planes) {
					std::vector<video::S3DVertex> next;
					for (size_t k = 0; k < poly.size(); k++) {
						const video::S3DVertex &p0 = poly[k], &p1 = poly[(k + 1) % poly.size()];
						const v3f d0 = local(p0), d1 = local(p1);
						const double f0 = plane.at(d0.X, d0.Y, d0.Z), f1 = plane.at(d1.X, d1.Y, d1.Z);
						if (f0 >= -ON)
							next.push_back(p0);
						if ((f0 < -ON && f1 > ON) || (f0 > ON && f1 < -ON)) {
							const f32 f = (f32)(f0 / (f0 - f1));
							video::S3DVertex x = p0;
							x.Pos = p0.Pos + (p1.Pos - p0.Pos) * f;
							x.TCoords = p0.TCoords + (p1.TCoords - p0.TCoords) * f;
							x.Color = p1.Color.getInterpolated(p0.Color, f);
							next.push_back(x);
						}
					}
					poly = std::move(next);
				}
				if (poly.size() < 3)
					continue;
				const bool fits = buf.vertices.size() + poly.size() <= U16_MAX;
				if (!fits && (spilled.size() == mine || spilled.back().vertices.size() + poly.size() > U16_MAX))
					spilled.emplace_back(buf.layer);
				PreMeshBuffer &into = fits ? buf : spilled.back();
				std::vector<u16> &indices = fits ? kept : into.indices;
				const size_t base = into.vertices.size();
				into.vertices.insert(into.vertices.end(), poly.begin(), poly.end());
				for (size_t k = 1; k + 1 < poly.size(); k++)
					indices.insert(indices.end(), { (u16)base, (u16)(base + k), (u16)(base + k + 1) });
			}
			buf.indices = std::move(kept);
		}
		for (PreMeshBuffer &b : spilled)
			layer.push_back(std::move(b));
	}
}

} // namespace
