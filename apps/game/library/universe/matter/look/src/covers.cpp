// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/look/src/canvas.h"
#include <algorithm>
#include <cmath>

/*
	A cover painted over what it covers (sprint 194): its colour its substances', what of each pixel it covers
	by how it grows. Painted on the world's grid like block(): SPAN blocks a side, its noise periodic over them,
	so the grass on one block runs on into the next. A side is each block's own fringe, hanging from its top
	row down as far as the cover reaches; nothing on a bottom (no overlay there at all).
*/
namespace look {

namespace {

using namespace detail;

// What a pixel of the cover is: covered or not, and how light (1 its colour)
struct Pixel
{
	bool on = false;
	float light = 1;
};

struct Field
{
	const Cover &cover;
	int n;      // a block's pixels a side
	int period; // the texture's: n × SPAN
	uint32_t seed;
	// smooth noise over the texture at `cells` pixels a cell, repeating with it
	float smooth(float x, float y, float cells, uint32_t salt) const
	{
		const int p = std::max(1, (int)std::lround(period / cells));
		return noise::periodic(x * p / period, y * p / period, p, seed * 13 + salt);
	}
	float speck(int x, int y, uint32_t salt) const { return noise::unit(noise::hash(x, y, seed, salt)); }
	// on a top, at (x, y) of the texture
	Pixel top(int x, int y) const;
	// on a side, at column x, `down` pixels under its block's top
	Pixel side(int x, int down) const;
};

// Its colour: its substances by volume, ruled by what tints; fine clear grains scatter light, so snow and frost
// are white though ice is clear
Rgb colourOf(const Cover &cover);
Tile tile(const Field &f, bool top, Rgb colour);

} // namespace

CoverTiles cover(const Cover &cover, const Style &style, uint32_t seed)
{
	const int n = std::clamp(style.size, 1, 1024);
	const Field f{ .cover = cover, .n = n, .period = n * SPAN, .seed = seed };
	const Rgb colour = colourOf(cover);
	return { .top = tile(f, true, colour), .side = tile(f, false, colour) };
}

std::string coverTexture(const std::string &id, Face face)
{
	return "tf_cover_" + id + (face == Face::Top ? "_top.png" : "_side.png");
}

namespace {

Pixel Field::top(int x, int y) const
{
	const float d = cover.density, s = cover.size * n / 16.f;
	switch (cover.growth) {
	case Growth::Blades: {
		// tips seen from above, thick where the sward's thick
		const float thick = smooth(x, y, 6 * s, 1);
		const float u = speck(x, y, 2);
		return { u * 0.55f + thick * 0.45f < d + 0.1f, 0.75f + 0.4f * u };
	}
	case Growth::Tufts: {
		const float clump = smooth(x, y, 3 * s, 3) * 0.75f + speck(x, y, 4) * 0.25f;
		return { clump < d, 1.15f - 0.45f * clump / std::max(d, 0.05f) };
	}
	case Growth::Patches: {
		const float patch = smooth(x, y, 5 * s, 5) * 0.7f + smooth(x, y, 1.5f * s, 6) * 0.3f;
		return { patch < 0.2f + d * 0.6f, 0.85f + 0.3f * speck(x, y, 7) };
	}
	case Growth::Powder: {
		const float drift = smooth(x, y, 8 * s, 8);
		return { speck(x, y, 9) * 0.3f + drift * 0.7f < d + 0.15f, 0.84f + 0.2f * speck(x, y, 10) + 0.08f * drift };
	}
	case Growth::Crystals: {
		// one crystal a cell, its facets lit as they face
		const int c = std::max(1, (int)std::lround(s));
		const int cx = (x / c) % (period / c), cy = (y / c) % (period / c);
		const float u = noise::unit(noise::hash(cx, cy, seed, 11));
		// a facet lit or shaded by how the crystal lies, and now and then a glint
		const float facing = 0.75f + 0.45f * noise::unit(noise::hash(cx, cy, seed, 12));
		const float glint = speck(x, y, 13) > 0.93f ? 1.25f : 1.f;
		return { u < d && speck(x, y, 14) < 0.9f, facing * glint };
	}
	}
	return {};
}

Pixel Field::side(int x, int down) const
{
	const float reach = cover.reach * n, s = cover.size * n / 16.f;
	if (reach <= 0)
		return {};
	switch (cover.growth) {
	case Growth::Blades: {
		// each blade hangs its own length over the edge, lighter at its tip
		const float len = reach * (0.45f + 0.9f * speck(x, 0, 21)) * (0.7f + 0.6f * smooth(x, 0, 4 * s, 22));
		return { down < len, 0.7f + 0.45f * (down / std::max(len, 1.f)) };
	}
	case Growth::Tufts: {
		const float len = reach * (0.4f + 0.8f * smooth(x, 0, 2.5f * s, 23));
		return { down < len, 1.1f - 0.3f * down / std::max(len, 1.f) };
	}
	case Growth::Powder: {
		// a cap, its edge wavering
		const float len = reach * (0.75f + 0.5f * smooth(x, 0, 5 * s, 24)) + speck(x, down, 25) * 1.2f - 0.6f;
		return { down < len, 0.95f - 0.15f * down / std::max(len, 1.f) };
	}
	case Growth::Patches:
	case Growth::Crystals: {
		// as on a top, thinning down the side as far as it reaches
		if (down >= reach)
			return {};
		Pixel p = top(x, down + n * 7);
		p.on = p.on && speck(x, down, 26) < 1.2f - down / std::max(reach, 1.f) * 0.6f;
		return p;
	}
	}
	return {};
}

Rgb colourOf(const Cover &cover)
{
	const Material m{ .matrix = cover.parts };
	const Pick pick = picks(m);
	// what's clear (the water in a leaf) is seen through, so it colours nothing: each weighed by how much it
	// tints and how little it lets through
	Rgb sum{};
	float total = 0, clear = 0;
	for (size_t i = 0; i < pick.minerals.size(); i++) {
		const Mineral &min = *pick.minerals[i];
		const float w = pick.volume[i] * min.tint * (1 - min.clarity);
		const Rgb c = colours::rgb(min.colour);
		sum = { sum.r + c.r * w, sum.g + c.g * w, sum.b + c.b * w };
		total += w;
		clear += pick.volume[i] * min.clarity;
	}
	Rgb c = total > 0 ? colours::scale(sum, 1 / total) : Rgb{ 1, 1, 1 };
	// fine clear grains scatter every colour alike: snow and frost are white though ice is clear
	if (cover.growth == Growth::Powder || cover.growth == Growth::Crystals)
		c = colours::mix(c, { 0.97f, 0.98f, 1.f }, std::min(1.f, 1.15f * clear));
	return c;
}

Tile tile(const Field &f, bool top, Rgb colour)
{
	const int side = f.period;
	Tile out{ .size = side, .rgba = std::vector<uint8_t>((size_t)side * side * 4) };
	const auto byte = [](float v) { return (uint8_t)std::lround(std::clamp(v, 0.f, 1.f) * 255); };
	for (int y = 0; y < side; y++)
		for (int x = 0; x < side; x++) {
			const Pixel p = top ? f.top(x, y) : f.side(x, y % f.n);
			if (!p.on)
				continue;
			const Rgb c = colours::vary(colours::scale(colour, p.light), 0.06f, noise::hash(x, y, f.seed, 31));
			uint8_t *px = &out.rgba[((size_t)y * side + x) * 4];
			px[0] = byte(c.r);
			px[1] = byte(c.g);
			px[2] = byte(c.b);
			px[3] = 255;
		}
	return out;
}

} // namespace

} // namespace look
