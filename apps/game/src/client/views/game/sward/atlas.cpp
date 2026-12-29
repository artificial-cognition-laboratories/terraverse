// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/sward/atlas.h"
#include "library/platform/trace/trace.h"
#include "src/client/render/textures/texturesource.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/system/log.h"
#include <IImage.h>
#include <ITexture.h>
#include <IVideoDriver.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace sward {

namespace {

constexpr float ALPHA_REF = 0.5f; // as the alpha-tested material's (ALPHAMODE_CLIP)
constexpr u32 LEVELS = 7;         // a slot's own: 64 texels down to one
constexpr u32 WIDE = 32;          // slots a row: the texture 2048 texels wide

// RGBA, a slot's texels at one level, colour not premultiplied
using Texels = std::vector<float>;
Texels slotOf(video::IImage *image);
// How much of a slot a picture `pixels` across (or down) takes: a whole number of texels each
u32 taken(u32 pixels);
Texels halved(const Texels &from, u32 side);
void keepCoverage(Texels &level, float coverage);
float coverageOf(const Texels &level, float scale);

} // namespace

Atlas::Atlas(Opts o) :
	o(o)
{
	TF_ZONE("Herbs: atlas");
	struct Slot
	{
		content_t content;
		Texels texels;
		core::dimension2du picture;
	};
	std::vector<Slot> slots;
	for (u32 c = 0; c < o.ndef->size(); c++) {
		const ContentFeatures &f = o.ndef->get((content_t)c);
		if (f.drawtype != NDT_PLANTLIKE || f.name.empty() || f.tiledef[0].name.empty())
			continue;
		video::IImage *image = o.textures->getImage(f.tiledef[0].name);
		if (!image) {
			warningstream << "herbs: " << f.name << "'s picture " << f.tiledef[0].name << " couldn't be made: not drawn" << std::endl;
			continue;
		}
		slots.push_back({ (content_t)c, slotOf(image), image->getDimension() });
		image->drop();
	}
	if (slots.empty())
		return;
	const u32 rows = ((u32)slots.size() + WIDE - 1) / WIDE;
	u32 high = 1;
	while (high < rows * SLOT)
		high *= 2;
	const core::dimension2du size(WIDE * SLOT, high);
	// every level of each slot, the texture's levels as they're laid out
	std::vector<std::vector<u8>> levels(LEVELS);
	for (u32 l = 0; l < LEVELS; l++)
		levels[l].assign((size_t)(size.Width >> l) * (size.Height >> l) * 4, 0);
	for (size_t s = 0; s < slots.size(); s++) {
		const u32 sx = (u32)(s % WIDE), sy = (u32)(s / WIDE);
		Texels level = std::move(slots[s].texels);
		const float coverage = coverageOf(level, 1);
		for (u32 l = 0; l < LEVELS; l++) {
			const u32 side = SLOT >> l, pitch = size.Width >> l;
			if (l > 0) {
				level = halved(level, side * 2);
				keepCoverage(level, coverage);
			}
			for (u32 y = 0; y < side; y++)
				for (u32 x = 0; x < side; x++) {
					u8 *out = &levels[l][(((size_t)(sy * side + y)) * pitch + sx * side + x) * 4];
					const float *in = &level[((size_t)y * side + x) * 4];
					// (ECF_A8R8G8B8's bytes: blue, green, red, alpha)
					out[0] = (u8)std::lround(std::clamp(in[2], 0.f, 1.f) * 255);
					out[1] = (u8)std::lround(std::clamp(in[1], 0.f, 1.f) * 255);
					out[2] = (u8)std::lround(std::clamp(in[0], 0.f, 1.f) * 255);
					out[3] = (u8)std::lround(std::clamp(in[3], 0.f, 1.f) * 255);
				}
		}
		const float u0 = (float)(sx * SLOT) / size.Width, v0 = (float)(sy * SLOT) / size.Height;
		const core::dimension2du &d = slots[s].picture;
		m_slots[slots[s].content] = Sprite{ .uv = core::rectf(u0, v0, u0 + (float)taken(d.Width) / size.Width, v0 + (float)taken(d.Height) / size.Height),
			.tall = (float)d.Height / std::max(1u, d.Width) };
	}
	// made with mip levels (the driver's, of level 0), then the slots' own written over them
	video::IImage *top = o.driver->createImageFromData(video::ECF_A8R8G8B8, size, levels[0].data(), false, false);
	const bool mips = o.driver->getTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS);
	o.driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, true);
	m_texture = o.driver->addTexture("herbs atlas", top);
	o.driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, mips);
	top->drop();
	if (!m_texture)
		throw std::runtime_error("herbs: the atlas texture couldn't be made");
	m_texture->grab();
	for (u32 l = 1; l < LEVELS; l++) {
		void *at = m_texture->lock(video::ETLM_WRITE_ONLY, l);
		if (!at)
			throw std::runtime_error("herbs: the atlas's mip level " + std::to_string(l) + " couldn't be written");
		std::copy(levels[l].begin(), levels[l].end(), (u8 *)at);
		m_texture->unlock();
	}
	infostream << "herbs: " << slots.size() << " sprites in a " << size.Width << " × " << size.Height << " atlas" << std::endl;
	trace::owned("Herbs: atlas", (size_t)size.Width * size.Height * 4 * 4 / 3, slots.size());
}

Atlas::~Atlas()
{
	if (m_texture) {
		m_texture->drop();
		o.driver->removeTexture(m_texture);
	}
}

std::optional<Atlas::Sprite> Atlas::of(content_t content) const
{
	const auto it = m_slots.find(content);
	return it == m_slots.end() ? std::nullopt : std::optional(it->second);
}

namespace {

u32 taken(u32 pixels)
{
	return pixels == 0 || pixels > Atlas::SLOT ? Atlas::SLOT : Atlas::SLOT / pixels * pixels;
}

// A picture in a slot's top left, blown up by whole texels (one bigger than the slot, down to it): a pixel sprite stays
// sharp, every pixel the same size; clear past it
Texels slotOf(video::IImage *image)
{
	const core::dimension2du d = image->getDimension();
	const u32 wide = taken(d.Width), high = taken(d.Height);
	Texels out((size_t)Atlas::SLOT * Atlas::SLOT * 4);
	for (u32 y = 0; y < high; y++)
		for (u32 x = 0; x < wide; x++) {
			const video::SColor c = image->getPixel(x * d.Width / wide, y * d.Height / high);
			float *o = &out[((size_t)y * Atlas::SLOT + x) * 4];
			o[0] = c.getRed() / 255.f, o[1] = c.getGreen() / 255.f, o[2] = c.getBlue() / 255.f, o[3] = c.getAlpha() / 255.f;
		}
	return out;
}

// A level half as wide: each texel's four averaged, their colour by how much of each is there
Texels halved(const Texels &from, u32 side)
{
	const u32 half = side / 2;
	Texels out((size_t)half * half * 4);
	for (u32 y = 0; y < half; y++)
		for (u32 x = 0; x < half; x++) {
			float rgb[3] = {}, alpha = 0;
			for (u32 k = 0; k < 4; k++) {
				const float *in = &from[((size_t)(2 * y + k / 2) * side + 2 * x + k % 2) * 4];
				for (int c = 0; c < 3; c++)
					rgb[c] += in[c] * in[3];
				alpha += in[3];
			}
			float *o = &out[((size_t)y * half + x) * 4];
			for (int c = 0; c < 3; c++)
				o[c] = alpha > 0 ? rgb[c] / alpha : 0;
			o[3] = alpha / 4;
		}
	return out;
}

// The share of a level's texels drawn (alpha over the reference) with its alpha scaled
float coverageOf(const Texels &level, float scale)
{
	size_t drawn = 0, n = level.size() / 4;
	for (size_t i = 0; i < n; i++)
		drawn += level[i * 4 + 3] * scale >= ALPHA_REF;
	return n ? (float)drawn / n : 0;
}

// Its alpha scaled so as much of it's drawn as at full size (the nearest it comes, by halving the range)
void keepCoverage(Texels &level, float coverage)
{
	if (coverage <= 0)
		return;
	float low = 0, high = 4;
	for (int i = 0; i < 12; i++) {
		const float mid = (low + high) / 2;
		(coverageOf(level, mid) < coverage ? low : high) = mid;
	}
	for (size_t i = 3; i < level.size(); i += 4)
		level[i] = std::min(1.f, level[i] * high);
}

} // namespace

} // namespace sward
