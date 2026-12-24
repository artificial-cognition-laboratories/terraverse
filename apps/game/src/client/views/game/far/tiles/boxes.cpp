// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/boxes.h"
#include "src/client/views/game/far/grain.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include <IVideoDriver.h>
#include <algorithm>
#include <cmath>
#include <string>

namespace far {

namespace {
// A tile's faces as Boxes::faces has them, and where each block's start (Boxes::m_starts)
struct Listed
{
	std::vector<float> codes;
	std::array<u32, Boxes::BLOCKS * Boxes::BLOCKS + 1> starts;
};
// (`span`: the most cells a level top's merged across, each way)
Listed listed(const Relief &relief, s32 span);
// The most cells a flat top may span before it sags off the planet's curve by a tenth of a cell: from how far the
// tile's middle corner stands off the plane of its four
s32 spanOf(const std::vector<float> &corners, float cell);
// Each cell's canopy: which of the nine cells round it (itself among them) have a crown over them, a bit each
template <typename Texel>
void canopy(Texel &texel, const std::vector<float> &plants, int row);
} // namespace

std::unique_ptr<Boxes> Boxes::upload(const Opts &o)
{
	const Relief &relief = o.relief;
	const std::vector<float> &corners = o.corners, &smooth = o.smooth;
	const Grain *grain = o.grain;
	if (corners.size() != (size_t)(TILE + 1) * (TILE + 1) * 6 || relief.rim.size() != (size_t)4 * TILE)
		throw BaseException("far: a tile's boxes need its corners and its rim (Tiling::corners, Relief::rim)");
	const Listed faces = listed(relief, spanOf(corners, (float)relief.key.cell()));
	const u32 faced = FACES + (u32)((faces.codes.size() + SHAPE_W * 4 - 1) / (SHAPE_W * 4));
	const bool planted = std::any_of(relief.plants.begin(), relief.plants.end(), [](float v) { return v != 0.f; });
	const s32 plants_row = planted ? (s32)faced : -1;
	const u32 rows = faced + (planted ? (u32)TILE : 0u);
	std::vector<float> shape((size_t)SHAPE_W * rows * 4, 0.f);
	std::copy(faces.codes.begin(), faces.codes.end(), shape.begin() + (size_t)FACES * SHAPE_W * 4);
	if (relief.smooth.size() != (size_t)(TILE + 1) * (TILE + 1))
		throw BaseException("far: a tile's boxes need its smooth corners (Relief::smooth)");
	if (smooth.size() != (size_t)(TILE + 1) * (TILE + 1) * 8)
		throw BaseException("far: a tile's boxes need its smooth corners' texels (smooth::texels)");
	std::copy(smooth.begin(), smooth.end(), shape.begin() + (size_t)SMOOTH * SHAPE_W * 4);
	bool whole = std::none_of(relief.smooth.begin(), relief.smooth.end(), [](float h) { return h == Relief::NO; });
	for (s32 j = 0; j < TILE && whole; j++)
		for (s32 i = 0; i < TILE && whole; i++)
			whole = relief.heights[(size_t)j * Relief::WIDE + i] > Relief::NO;
	const auto texel = [&](int x, int y) { return &shape[((size_t)y * SHAPE_W + x) * 4]; };
	for (int y = 0; y < Relief::HIGH; y++)
		for (int x = 0; x < Relief::WIDE; x++) {
			const size_t at = (size_t)y * Relief::WIDE + x;
			float *t = texel(x, y);
			t[0] = relief.heights[at];
			t[1] = (float)(relief.tops[at] & 0xffffff);
			t[2] = (float)(relief.sides[at] & 0xffffff);
			t[3] = -1.f;
		}
	if (grain)
		for (int j = 0; j < TILE; j++)
			for (int i = 0; i < TILE; i++) {
				const u32 layers = grain->of(relief.blocks[(size_t)j * TILE + i]);
				if (layers != Grain::NONE)
					shape[Relief::texel(0, i, j) * 4 + 3] = (float)layers;
			}
	// (a wet cell's grain is its water's: none. Its depth in its place, −2 − blocks, so the shader lights it as water:
	// far_globe_shader's WET)
	for (size_t at = 0; at < relief.deep.size(); at++)
		if (relief.deep[at] != Relief::DRY)
			texel((int)(at % Relief::WIDE), (int)(at / Relief::WIDE))[3] = -2.f - relief.deep[at];
	for (int j = 0; j <= TILE; j++)
		for (int i = 0; i <= TILE; i++)
			for (int a = 0; a < 3; a++) {
				const int at = 2 * (j * (TILE + 1) + i);
				texel(at % SHAPE_W, CORNERS + at / SHAPE_W)[a] = corners[((size_t)j * (TILE + 1) + i) * 6 + a];
				texel((at + 1) % SHAPE_W, CORNERS + (at + 1) / SHAPE_W)[a] = corners[((size_t)j * (TILE + 1) + i) * 6 + 3 + a];
			}
	for (int t = 0; t < TILE; t++)
		for (int side = 0; side < 4; side++)
			texel(t, RIM)[side] = relief.rim[(size_t)side * TILE + t];
	if (planted) {
		for (int j = 0; j < TILE; j++)
			for (int i = 0; i < TILE; i++)
				for (int a = 0; a < 4; a++)
					texel(i, plants_row + j)[a] = relief.plants[((size_t)j * TILE + i) * 4 + a];
		canopy(texel, relief.plants, plants_row);
	}
	std::unique_ptr<Boxes> b(new Boxes(o.shapes));
	b->m_high = rows;
	b->m_plants = plants_row;
	b->m_whole = whole;
	b->m_starts = faces.starts;
	for (const float code : faces.codes) {
		const s32 kind = (s32)code % KINDS;
		b->m_kinds[kind == TOP ? 0 : kind < SKIRTS ? 1 : 2]++;
	}
	// (a skirt hangs two cells under the lowest: far_globe_shader's SKIRT)
	const float low = relief.low - 2.f * (float)relief.key.cell(), high = relief.high;
	for (size_t c = 0; c < corners.size(); c += 6)
		for (const float h : { low, high }) {
			const v3f p = v3f(corners[c] + corners[c + 3] * h, corners[c + 1] + corners[c + 4] * h, corners[c + 2] + corners[c + 5] * h) * BS;
			if (c == 0 && h == low)
				b->m_box.reset(p);
			else
				b->m_box.addInternalPoint(p);
		}
	// each block's: its cells' tops and the ring round them (a wall goes down to its neighbour's top), its skirt under
	// the lowest, on its corners
	const auto top = [&](s32 i, s32 j) {
		if (i >= 0 && i < TILE && j >= 0 && j < TILE)
			return relief.heights[(size_t)j * Relief::WIDE + i];
		if ((i < 0 || i >= TILE) && (j < 0 || j >= TILE))
			return Relief::NO;
		const s32 side = i >= TILE ? 0 : i < 0 ? 1 : j >= TILE ? 2 : 3;
		return relief.rim[(size_t)side * TILE + (side < 2 ? j : i)];
	};
	for (s32 bj = 0; bj < BLOCKS; bj++)
		for (s32 bi = 0; bi < BLOCKS; bi++) {
			float lo = high, hi = low;
			for (s32 j = bj * BLOCK - 1; j <= (bj + 1) * BLOCK; j++)
				for (s32 i = bi * BLOCK - 1; i <= (bi + 1) * BLOCK; i++) {
					const float h = top(i, j);
					if (h <= Relief::NO)
						continue;
					lo = std::min(lo, h);
					hi = std::max(hi, h);
				}
			if (lo > hi) // (no cell of it there: the tile's)
				lo = low, hi = high;
			lo -= 2.f * (float)relief.key.cell();
			aabb3f &box = b->m_block_boxes[(size_t)bj * BLOCKS + bi];
			bool first = true;
			for (s32 j = bj * BLOCK; j <= (bj + 1) * BLOCK; j++)
				for (s32 i = bi * BLOCK; i <= (bi + 1) * BLOCK; i++) {
					const size_t c = ((size_t)j * (TILE + 1) + i) * 6;
					for (const float h : { lo, hi }) {
						const v3f p = v3f(corners[c] + corners[c + 3] * h, corners[c + 1] + corners[c + 4] * h, corners[c + 2] + corners[c + 5] * h) * BS;
						if (first)
							box.reset(p);
						else
							box.addInternalPoint(p);
						first = false;
					}
				}
		}
	b->m_shape = o.shapes.put(shape.data(), (u32)SHAPE_W * rows);
	return b;
}

irr_ptr<scene::SMeshBufferLightMap> Boxes::faces()
{
	auto b = make_irr<scene::SMeshBufferLightMap>();
	auto &vertices = b->Vertices->Data;
	auto &indices = b->Indices->Data;
	for (s32 slot = 0; slot < MOST; slot++) {
		const u16 base = (u16)vertices.size();
		for (s32 corner = 0; corner < 4; corner++)
			vertices.emplace_back(v3f(0), v3f(0, 1, 0), video::SColor(255, 255, 255, 255), v2f((f32)slot, (f32)corner), v2f(0, 0));
		indices.insert(indices.end(), { base, (u16)(base + 1), (u16)(base + 2), base, (u16)(base + 2), (u16)(base + 3) });
	}
	// (its own space, not the planet's: drawn unculled, View culls by the tile)
	b->setBoundingBox(aabb3f(v3f(0), v3f((f32)TILE, 1, (f32)TILE)));
	b->setHardwareMappingHint(scene::EHM_STATIC);
	return b;
}

irr_ptr<scene::SMeshBufferLightMap> Boxes::smooth()
{
	auto b = make_irr<scene::SMeshBufferLightMap>();
	auto &vertices = b->Vertices->Data;
	auto &indices = b->Indices->Data;
	const auto vertex = [&](s32 i, s32 j, u32 alpha, f32 foot) {
		vertices.emplace_back(v3f(0), v3f(0, 1, 0), video::SColor(alpha, 255, 255, 255), v2f((f32)i, (f32)j), v2f(foot, 0));
		return (u16)(vertices.size() - 1);
	};
	for (s32 j = 0; j <= TILE; j++)
		for (s32 i = 0; i <= TILE; i++)
			vertex(i, j, 255, 0);
	const auto at = [](s32 i, s32 j) { return (u16)(j * (TILE + 1) + i); };
	for (s32 j = 0; j < TILE; j++)
		for (s32 i = 0; i < TILE; i++) {
			const u16 a = at(i, j), b2 = at(i, j + 1), c = at(i + 1, j + 1), d = at(i + 1, j);
			indices.insert(indices.end(), { a, b2, c, a, c, d });
		}
	// each edge's skirt, along its corners (the far view's drawn unculled: either side shows)
	const s32 EDGES[4][4] = { { TILE, 0, 0, 1 }, { 0, TILE, 0, -1 }, { TILE, TILE, -1, 0 }, { 0, 0, 1, 0 } };
	for (const auto &e : EDGES) {
		u16 last_top = 0, last_foot = 0;
		for (s32 t = 0; t <= TILE; t++) {
			const s32 i = e[0] + e[2] * t, j = e[1] + e[3] * t;
			const u16 top = vertex(i, j, 0, 0), foot = vertex(i, j, 0, 1);
			if (t > 0)
				indices.insert(indices.end(), { last_foot, last_top, top, last_foot, top, foot });
			last_top = top;
			last_foot = foot;
		}
	}
	b->setBoundingBox(aabb3f(v3f(0), v3f((f32)TILE, 1, (f32)TILE)));
	b->setHardwareMappingHint(scene::EHM_STATIC);
	return b;
}

std::vector<Boxes::Run> Boxes::under(const float (&hole)[4]) const
{
	const auto span = [](float a, float b) {
		return std::pair<s32, s32>{ std::clamp((s32)std::floor(a / BLOCK), 0, BLOCKS - 1),
			std::clamp((s32)std::ceil(b / BLOCK) - 1, 0, BLOCKS - 1) };
	};
	const auto [i0, i1] = span(hole[0], hole[2]);
	const auto [j0, j1] = span(hole[1], hole[3]);
	std::vector<Run> runs;
	for (s32 j = j0; j <= j1; j++) {
		const u32 first = m_starts[(size_t)j * BLOCKS + i0], end = m_starts[(size_t)j * BLOCKS + i1 + 1];
		if (end > first)
			runs.push_back({ first, end - first });
	}
	return runs;
}

Boxes::~Boxes()
{
	m_shapes.give(m_shape);
}

namespace {

Listed listed(const Relief &relief, s32 span)
{
	const auto height = [&](s32 i, s32 j) { return relief.heights[(size_t)j * Relief::WIDE + i]; };
	// (as far_globe_shader's beside: east, west, north, south)
	static constexpr s32 WAYS[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	Listed out;
	for (s32 bj = 0; bj < Boxes::BLOCKS; bj++)
		for (s32 bi = 0; bi < Boxes::BLOCKS; bi++) {
			out.starts[(size_t)bj * Boxes::BLOCKS + bi] = (u32)out.codes.size();
			// its tops, level ones merged as greedy meshing does: a run across, then down while each row of it is
			// level with it (the shader colours each pixel by its own cell, far_globe_shader). Its size over the code:
			// (w − 1) · BLOCK + h − 1, times every cell's kinds
			std::array<bool, Boxes::BLOCK * Boxes::BLOCK> merged{};
			const s32 i0 = bi * Boxes::BLOCK, j0 = bj * Boxes::BLOCK, i1 = i0 + Boxes::BLOCK, j1 = j0 + Boxes::BLOCK;
			const auto taken = [&](s32 i, s32 j) -> bool & { return merged[(size_t)(j - j0) * Boxes::BLOCK + (i - i0)]; };
			for (s32 j = j0; j < j1; j++)
				for (s32 i = i0; i < i1; i++) {
					const float h = height(i, j);
					if (h <= Relief::NO || taken(i, j))
						continue;
					s32 w = 1, d = 1;
					while (i + w < i1 && w < span && !taken(i + w, j) && height(i + w, j) == h)
						w++;
					for (bool level = true; level && j + d < j1 && d < span;) {
						for (s32 k = 0; k < w && level; k++)
							level = !taken(i + k, j + d) && height(i + k, j + d) == h;
						if (level)
							d++;
					}
					for (s32 b = 0; b < d; b++)
						for (s32 a = 0; a < w; a++)
							taken(i + a, j + b) = true;
					const s32 size = (w - 1) * Boxes::BLOCK + d - 1;
					out.codes.push_back((float)((j * TILE + i) * Boxes::KINDS + Boxes::TOP + size * Boxes::MOST));
				}
			// its sides: a wall from a lower neighbour's top up to its own; a skirt toward the edge, or no cell beside.
			// Each way, cells in a run along it with the same top and the same beside merged into one face (its
			// size as a top's: east and west down the run, north and south across)
			for (s32 w = 0; w < 4; w++) {
				const bool down = WAYS[w][0] != 0; // (east, west: the run's along j)
				// a cell's side this way: its kind (a wall, a skirt, both or neither), its top, its neighbour's
				struct Side
				{
					bool wall = false, skirt = false;
					float h = 0, b = 0;
					bool operator==(const Side &) const = default;
				};
				const auto side = [&](s32 i, s32 j) {
					Side o{ .h = height(i, j) };
					if (o.h <= Relief::NO)
						return o;
					const s32 ni = i + WAYS[w][0], nj = j + WAYS[w][1];
					const bool outside = ni < 0 || nj < 0 || ni >= TILE || nj >= TILE;
					o.b = outside ? relief.rim[(size_t)w * TILE + (down ? j : i)] : height(ni, nj);
					o.wall = o.b > Relief::NO && o.b < o.h;
					o.skirt = outside || o.b <= Relief::NO;
					return o;
				};
				for (s32 p = 0; p < Boxes::BLOCK; p++)
					for (s32 q = 0; q < Boxes::BLOCK;) {
						const auto cell = [&](s32 at) { return down ? std::pair{ i0 + p, j0 + at } : std::pair{ i0 + at, j0 + p }; };
						const auto [i, j] = cell(q);
						const Side first = side(i, j);
						s32 n = 1;
						while (q + n < Boxes::BLOCK && n < span && (first.wall || first.skirt)) {
							const auto [ni, nj] = cell(q + n);
							if (!(side(ni, nj) == first))
								break;
							n++;
						}
						const s32 size = down ? n - 1 : (n - 1) * Boxes::BLOCK;
						const s32 code = (j * TILE + i) * Boxes::KINDS + size * Boxes::MOST;
						if (first.wall)
							out.codes.push_back((float)(code + Boxes::WALLS + w));
						if (first.skirt)
							out.codes.push_back((float)(code + Boxes::SKIRTS + w));
						q += n;
					}
			}
		}
	out.starts[Boxes::BLOCKS * Boxes::BLOCKS] = (u32)out.codes.size();
	return out;
}

} // namespace

namespace {

template <typename Texel>
void canopy(Texel &texel, const std::vector<float> &plants, int row)
{
	// whether a cell has a crown over it, as the shader's crownAt reads its plants' third (far::paintedPlants)
	const auto has = [&](int i, int j) {
		if (i < 0 || j < 0 || i >= TILE || j >= TILE)
			return false;
		float v = plants[((size_t)j * TILE + i) * 4 + 2];
		if (v < 0.5f)
			return false;
		v -= 1.f;
		return std::floor(v / CROWN_SPAN) >= std::fmod(v, CROWN_SPAN);
	};
	for (int j = 0; j < TILE; j++)
		for (int i = 0; i < TILE; i++) {
			int bits = 0;
			for (int dy = -1; dy <= 1; dy++)
				for (int dx = -1; dx <= 1; dx++)
					if (has(i + dx, j + dy))
						bits |= 1 << ((dy + 1) * 3 + dx + 1);
			const int n = j * TILE + i, t = n / 4;
			texel(Boxes::CANOPY_X + t % Boxes::CANOPY_WIDE, row + t / Boxes::CANOPY_WIDE)[n % 4] = (float)bits;
		}
}

} // namespace

namespace {
s32 spanOf(const std::vector<float> &corners, float cell)
{
	const auto at = [&](s32 i, s32 j) {
		const size_t c = ((size_t)j * (TILE + 1) + i) * 6;
		return v3f(corners[c], corners[c + 1], corners[c + 2]);
	};
	// (a sag grows with the square of the span: the tile's, TILE cells, scaled down to a tenth of a cell)
	const v3f plane = (at(0, 0) + at(TILE, 0) + at(0, TILE) + at(TILE, TILE)) * 0.25f;
	const float sag = (at(TILE / 2, TILE / 2) - plane).getLength();
	if (sag <= 0.f)
		return Boxes::BLOCK;
	return std::clamp((s32)std::floor((float)TILE * std::sqrt(0.1f * cell / sag)), 1, (s32)Boxes::BLOCK);
}
} // namespace

} // namespace far
