// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/mask.h"
#include "library/platform/trace/trace.h"
#include <optional>
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/log.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include <IVideoDriver.h>
#include <algorithm>
#include <cstring>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace far {

namespace {

// A region the near world reaches, wider than this many columns a side, is
// cut down to it round its middle (a near range is a few dozen). Its textures' side too (far_globe_shader:
// MASK_TEXELS).
constexpr u32 MOST = 256;

struct Column
{
	v2s16 at;                  // the map block column
	int64_t i, j;              // the grid cell its block starts at
	const std::vector<s16> *ys; // the blocks of it the near world has
};

// The 32 blocks from `base` a texel holds.
constexpr s16 BITS = 32;

// What the mask reads a near world column by
namespace nearby {

// The cell a map block column starts at, if it's one of the body's.
std::optional<planet::Atlas::Cell> columnCell(const planet::Atlas &atlas, int body, v2s16 column, s16 block)
{
	const int32_t x = column.X * MAP_BLOCKSIZE, z = column.Y * MAP_BLOCKSIZE;
	for (int32_t y : { (int32_t)block * MAP_BLOCKSIZE, 0 })
		if (const std::optional<planet::Atlas::Cell> c = atlas.cell({ x, y, z }))
			return c->body == body ? c : std::nullopt;
	return std::nullopt;
}

// Whether a column's blocks run unbroken from its lowest to its highest: one missing between them (not sent yet) is
// land the near world hasn't
bool whole(const std::vector<s16> &ys)
{
	const auto [low, high] = std::minmax_element(ys.begin(), ys.end());
	return std::set<s16>(ys.begin(), ys.end()).size() == (size_t)(*high - *low + 1);
}

int64_t floorDiv(int64_t a, int64_t b)
{
	return a / b - (a % b != 0 && (a < 0) != (b < 0));
}

// A column's blocks as a texel's bits (far/mask.h), and all above its highest: the
// air over the near world's ground is the near world's too. The server mostly sends
// no block that's all air, so the air over a hill wasn't the near world's, and the
// far land's cell there, at the column's whole height over the near world's smoothed
// ground, stood up through it: a sheet along every crest against the sky. (A column
// whose ground's block isn't drawn yet, under one that is, shows the far view's finest
// tile there, built for it as the column isn't whole, and never a coarse one: sprint 164.)
video::SColor bitsOf(const std::vector<s16> &ys, s16 base)
{
	uint32_t bits = 0;
	s16 highest = std::numeric_limits<s16>::min();
	for (s16 y : ys) {
		if (y >= base && y < base + BITS)
			bits |= 1u << (y - base);
		highest = std::max(highest, y);
	}
	for (s32 y = std::max<s32>(highest + 1, base); y < base + BITS; y++)
		bits |= 1u << (y - base);
	return video::SColor(bits >> 24 & 0xff, bits & 0xff, bits >> 8 & 0xff, bits >> 16 & 0xff);
}

} // namespace nearby

} // namespace

Mask::Mask(video::IVideoDriver *driver, const planet::Atlas &atlas, int body) :
	m_driver(driver), m_atlas(atlas), m_body(body)
{}

Mask::~Mask()
{
	drop();
}

void Mask::drop()
{
	for (auto &[_, f] : m_faces) {
		m_driver->removeTexture(f.texture);
		m_driver->removeTexture(f.plants);
	}
	m_faces.clear();
}

bool Mask::covers(int face, int64_t i0, int64_t j0, int64_t span) const
{
	const auto it = m_columns.find(face);
	if (it == m_columns.end())
		return false;
	const Columns &c = it->second;
	for (int64_t bj = nearby::floorDiv(j0 - c.phase_j, MAP_BLOCKSIZE); bj <= nearby::floorDiv(j0 + span - 1 - c.phase_j, MAP_BLOCKSIZE); bj++)
		for (int64_t bi = nearby::floorDiv(i0 - c.phase_i, MAP_BLOCKSIZE); bi <= nearby::floorDiv(i0 + span - 1 - c.phase_i, MAP_BLOCKSIZE); bi++)
			if (!c.blocks.count({ bi, bj }))
				return false;
	return true;
}

const Mask::Face *Mask::face(int face) const
{
	auto it = m_faces.find(face);
	return it == m_faces.end() ? nullptr : &it->second;
}

void Mask::update(const Coverage &coverage, const Planted &planted, s16 eye_block)
{
	if (coverage.generation() == m_generation && planted.generation == m_planted && eye_block == m_eye_block)
		return;
	m_generation = coverage.generation();
	m_planted = planted.generation;
	m_eye_block = eye_block;
	const s16 base = eye_block - BITS / 2;
	// (a face's textures written again in place where it's the same size: each made anew and the old deleted ran to
	// 4.5 ms, sprint 139; what's left over let go of at the end)
	std::map<int, Face> old = std::move(m_faces);
	m_faces.clear();

	// each column by its region's grid
	std::optional<trace::Zone> columning;
	static const u32 COLUMNS_ZONE = trace::intern("Far view: mask, columns");
	columning.emplace(COLUMNS_ZONE);
	const std::vector<terragen::Atlas::Grid> &grids = m_atlas.body(m_body).grids();
	std::map<int, std::vector<Column>> by;
	for (const auto &[column, ys] : coverage.columns()) {
		const std::optional<planet::Atlas::Cell> c = nearby::columnCell(m_atlas, m_body, column, ys.front());
		if (!c)
			continue; // seam
		int face = -1;
		for (size_t g = 0; g < grids.size(); g++)
			if (grids[g].region == c->region && grids[g].index == c->index)
				face = (int)g;
		if (face < 0)
			throw BaseException("far view: a near block's region has no grid");
		by[face].push_back({ column, c->i, c->j, &ys });
	}

	columning.reset();
	TF_ZONE("Far view: mask, textures");
	m_columns.clear();
	for (const auto &[face, columns] : by) {
		// a map block is 16 cells of its grid, from the same phase throughout (tiles
		// sit on the grid's multiples of planet::Atlas::TILE, slots on whole blocks)
		const int64_t phase_i = ((columns[0].i % MAP_BLOCKSIZE) + MAP_BLOCKSIZE) % MAP_BLOCKSIZE;
		const int64_t phase_j = ((columns[0].j % MAP_BLOCKSIZE) + MAP_BLOCKSIZE) % MAP_BLOCKSIZE;
		Columns &had = m_columns[face];
		had.phase_i = phase_i;
		had.phase_j = phase_j;
		for (const Column &c : columns)
			if (nearby::whole(*c.ys) && !coverage.waiting().count(c.at))
				had.blocks.emplace(nearby::floorDiv(c.i - phase_i, MAP_BLOCKSIZE), nearby::floorDiv(c.j - phase_j, MAP_BLOCKSIZE));
		int64_t ci0 = std::numeric_limits<int64_t>::max(), cj0 = ci0, ci1 = std::numeric_limits<int64_t>::min(), cj1 = ci1;
		for (const Column &c : columns) {
			if (((c.i - phase_i) % MAP_BLOCKSIZE) != 0 || ((c.j - phase_j) % MAP_BLOCKSIZE) != 0)
				throw BaseException("far view: a map block doesn't start on its grid's blocks");
			const int64_t ci = nearby::floorDiv(c.i, MAP_BLOCKSIZE), cj = nearby::floorDiv(c.j, MAP_BLOCKSIZE);
			ci0 = std::min(ci0, ci), ci1 = std::max(ci1, ci);
			cj0 = std::min(cj0, cj), cj1 = std::max(cj1, cj);
		}
		// round the middle, if it's more than a texture holds
		const auto fit = [](int64_t &lo, int64_t &hi) {
			if (hi - lo + 1 > MOST) {
				const int64_t mid = (lo + hi) / 2;
				lo = mid - MOST / 2;
				hi = lo + MOST - 1;
			}
		};
		fit(ci0, ci1);
		fit(cj0, cj1);
		const u32 width = (u32)(ci1 - ci0 + 1), height = (u32)(cj1 - cj0 + 1);

		// (every face's textures MOST a side, whatever it uses of them: made anew at each size, deleting the old
		// stalled the driver, 60 ms, every few frames moving: sprint 164)
		video::IImage *image = m_driver->createImage(video::ECF_A8R8G8B8, core::dimension2du(MOST, MOST));
		video::IImage *plants = m_driver->createImage(video::ECF_A8R8G8B8, core::dimension2du(MOST, MOST));
		image->fill(video::SColor(0, 0, 0, 0));
		plants->fill(video::SColor(0, 0, 0, 0));
		for (const Column &c : columns) {
			const int64_t ti = nearby::floorDiv(c.i, MAP_BLOCKSIZE) - ci0, tj = nearby::floorDiv(c.j, MAP_BLOCKSIZE) - cj0;
			if (ti < 0 || tj < 0 || ti >= width || tj >= height)
				continue;
			image->setPixel((u32)ti, (u32)tj, nearby::bitsOf(*c.ys, base));
			if (planted.columns && planted.columns->count(c.at))
				plants->setPixel((u32)ti, (u32)tj, video::SColor(255, 255, 255, 255));
		}
		if (const auto was = old.find(face); was != old.end()) {
			const auto rewrite = [](video::ITexture *texture, video::IImage *from) {
				void *to = texture->lock(video::ETLM_WRITE_ONLY);
				if (!to)
					throw BaseException("far view: the near world's mask couldn't be written");
				std::memcpy(to, from->getData(), from->getImageDataSizeInBytes());
				texture->unlock();
			};
			rewrite(was->second.texture, image);
			rewrite(was->second.plants, plants);
			image->drop();
			plants->drop();
			m_faces.emplace(face, Face{ was->second.texture, was->second.plants, ci0 * MAP_BLOCKSIZE + phase_i,
					cj0 * MAP_BLOCKSIZE + phase_j, width, height, base });
			old.erase(was);
			continue;
		}
		// a texel is a column, never blended with its neighbour's
		const bool mipmaps = m_driver->getTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS);
		m_driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, false);
		video::ITexture *texture = m_driver->addTexture(
				"far:mask:" + std::to_string((uintptr_t)this) + ":" + std::to_string(face), image);
		video::ITexture *planted_texture = m_driver->addTexture(
				"far:planted:" + std::to_string((uintptr_t)this) + ":" + std::to_string(face), plants);
		m_driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, mipmaps);
		image->drop();
		plants->drop();
		if (!texture || !planted_texture)
			throw BaseException("far view: the near world's mask couldn't be made");
		m_faces.emplace(face, Face{ texture, planted_texture, ci0 * MAP_BLOCKSIZE + phase_i, cj0 * MAP_BLOCKSIZE + phase_j, width, height, base });
	}
	TF_ZONE("Far view: mask, old let go");
	for (auto &[_, f] : old) {
		m_driver->removeTexture(f.texture);
		m_driver->removeTexture(f.plants);
	}
}

} // namespace far
