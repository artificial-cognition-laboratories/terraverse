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
Listed listed(const Relief &relief);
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
	const Listed faces = listed(relief);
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

Listed listed(const Relief &relief)
{
	const auto height = [&](s32 i, s32 j) { return relief.heights[(size_t)j * Relief::WIDE + i]; };
	// (as far_globe_shader's beside: east, west, north, south)
	static constexpr s32 WAYS[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	Listed out;
	for (s32 bj = 0; bj < Boxes::BLOCKS; bj++)
		for (s32 bi = 0; bi < Boxes::BLOCKS; bi++) {
			out.starts[(size_t)bj * Boxes::BLOCKS + bi] = (u32)out.codes.size();
			for (s32 j = bj * Boxes::BLOCK; j < (bj + 1) * Boxes::BLOCK; j++)
				for (s32 i = bi * Boxes::BLOCK; i < (bi + 1) * Boxes::BLOCK; i++) {
					const float h = height(i, j);
					if (h <= Relief::NO)
						continue; // (no cell: nothing drawn)
					const s32 code = (j * TILE + i) * Boxes::KINDS;
					out.codes.push_back((float)(code + Boxes::TOP));
					for (s32 w = 0; w < 4; w++) {
						const s32 ni = i + WAYS[w][0], nj = j + WAYS[w][1];
						const bool outside = ni < 0 || nj < 0 || ni >= TILE || nj >= TILE;
						const float b = outside ? relief.rim[(size_t)w * TILE + (WAYS[w][0] != 0 ? j : i)] : height(ni, nj);
						// a wall from a lower neighbour's top up to its own; a skirt toward the edge, or no cell beside
						if (b > Relief::NO && b < h)
							out.codes.push_back((float)(code + Boxes::WALLS + w));
						if (outside || b <= Relief::NO)
							out.codes.push_back((float)(code + Boxes::SKIRTS + w));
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

} // namespace far
