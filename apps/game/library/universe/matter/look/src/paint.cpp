// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/look/src/canvas.h"
#include <algorithm>
#include <cmath>

namespace look {

namespace {

// Light from the upper left: height shades, gloss and glints brighten, rims darken, a fine speckle over all
void light(detail::Canvas &canvas, const Style &style, uint32_t seed);
// The fine canvas averaged down to the tile's pixels, in linear light
detail::Canvas down(const detail::Canvas &canvas, int size, int samples);
Tile bytes(const detail::Canvas &canvas);

} // namespace

Tile paint(const Material &material, const Style &style, uint32_t seed, const Place &place)
{
	const int samples = std::clamp(style.samples, 1, 8);
	const int size = std::clamp(style.size, 1, 1024);
	detail::Canvas canvas(size * samples);
	const detail::Scale scale{ .style = style, .m = canvas.m, .per_px = canvas.m / 16.f };
	// each block's grains its own: no two faces side by side repeat (the first place's are the seed's, as the lab shows)
	const uint32_t here = place.x == 0 && place.y == 0 && place.z == 0 && place.face == Face::South ? seed
			: detail::noise::hash((uint32_t)place.x, (uint32_t)place.y, (uint32_t)place.z, seed * 8 + (uint32_t)place.face);
	if (!material.matrix.empty())
		detail::matrix(canvas, material, scale, here);
	light(canvas, style, here);
	// what's grown through it, crisp on the tile's own pixels, as a block shows it
	detail::Canvas tile = down(canvas, size, samples);
	detail::inclusions(tile, material, scale, seed, place);
	detail::veins(tile, material, scale, seed, place);
	return bytes(tile);
}

namespace {

void light(detail::Canvas &canvas, const Style &style, uint32_t seed)
{
	using namespace detail;
	const int m = canvas.m;
	const std::vector<float> h = canvas.height;
	for (int y = 0; y < m; y++)
		for (int x = 0; x < m; x++) {
			const int p = canvas.at(x, y);
			// facing the light: higher toward the upper left than the lower right
			const float slope = h[canvas.at(x - 1, y - 1)] - h[canvas.at(x + 1, y + 1)];
			const float shade = 1 + style.relief * slope;
			const float glow = style.sheen * (canvas.spot[p] + canvas.gloss[p] * std::max(0.f, slope) * 1.5f);
			const float dark = 1 - style.outline * canvas.rim[p];
			const float speck = 1 + style.noise * (noise::unit(noise::hash(x, y, seed, 99)) * 2 - 1);
			const Rgb c = colours::scale(canvas.colour[p], shade * dark * speck);
			canvas.colour[p] = { c.r + glow, c.g + glow, c.b + glow };
		}
}

detail::Canvas down(const detail::Canvas &canvas, int size, int samples)
{
	detail::Canvas t(size);
	const auto lin = [](float v) { v = std::clamp(v, 0.f, 1.f); return v * v; };
	const float n = (float)(samples * samples);
	for (int y = 0; y < size; y++)
		for (int x = 0; x < size; x++) {
			float r = 0, g = 0, b = 0, a = 0;
			for (int j = 0; j < samples; j++)
				for (int i = 0; i < samples; i++) {
					const detail::Rgb &c = canvas.colour[canvas.at(x * samples + i, y * samples + j)];
					r += lin(c.r);
					g += lin(c.g);
					b += lin(c.b);
					a += canvas.alpha[canvas.at(x * samples + i, y * samples + j)];
				}
			t.alpha[t.at(x, y)] = a / n;
			t.colour[t.at(x, y)] = { std::sqrt(r / n), std::sqrt(g / n), std::sqrt(b / n) };
		}
	return t;
}

Tile bytes(const detail::Canvas &canvas)
{
	const int size = canvas.m;
	Tile t{ .size = size, .rgba = std::vector<uint8_t>((size_t)size * size * 4) };
	const auto out = [](float v) { return (uint8_t)std::lround(std::clamp(v, 0.f, 1.f) * 255); };
	for (int p = 0; p < size * size; p++) {
		const detail::Rgb &c = canvas.colour[p];
		uint8_t *px = &t.rgba[(size_t)p * 4];
		px[0] = out(c.r);
		px[1] = out(c.g);
		px[2] = out(c.b);
		px[3] = out(canvas.alpha[p]);
	}
	return t;
}

} // namespace

} // namespace look
