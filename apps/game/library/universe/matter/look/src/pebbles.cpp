// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/look/src/canvas.h"
#include <algorithm>
#include <cmath>

// A material's colour from afar, and a rock's pebbles lying in loose ground (sprint 194: the stony soils)
namespace look {

uint32_t colour(const Material &material, float power)
{
	if (material.matrix.empty())
		return 0x808080;
	const detail::Rgb c = detail::picks(material).blend(power);
	const auto byte = [](float v) { return (uint32_t)std::lround(std::clamp(v, 0.f, 1.f) * 255); };
	return byte(c.r) << 16 | byte(c.g) << 8 | byte(c.b);
}

Tile pebbles(const Material &rock, float share, const Style &style, uint32_t seed)
{
	using namespace detail;
	Tile out = block(rock, style, seed);
	const int side = out.size, n = std::max(1, style.size);
	// a pebble a cell, jittered in it, each about a third of a block's sixteenth-grid across; how many cells hold
	// one sets the share
	const int cell = std::max(3, n * 5 / 16), cells = std::max(1, side / cell);
	const float radius = cell * 0.55f;
	const float keep = std::clamp(share * 1.6f, 0.f, 1.f);
	std::vector<float> lit((size_t)side * side, -1);
	for (int cy = 0; cy < cells; cy++)
		for (int cx = 0; cx < cells; cx++) {
			if (noise::unit(noise::hash(cx, cy, seed, 41)) >= keep)
				continue;
			const float px = (cx + 0.25f + 0.5f * noise::unit(noise::hash(cx, cy, seed, 42))) * cell;
			const float py = (cy + 0.25f + 0.5f * noise::unit(noise::hash(cx, cy, seed, 43))) * cell;
			const float r = radius * (0.7f + 0.6f * noise::unit(noise::hash(cx, cy, seed, 44)));
			const float squash = 0.7f + 0.5f * noise::unit(noise::hash(cx, cy, seed, 45));
			for (int y = (int)(py - r) - 1; y <= (int)(py + r) + 1; y++)
				for (int x = (int)(px - r) - 1; x <= (int)(px + r) + 1; x++) {
					const float dx = (x + 0.5f - px) / r, dy = (y + 0.5f - py) / (r * squash);
					const float d = dx * dx + dy * dy;
					if (d > 1)
						continue;
					// rounded: lit toward the upper left, dark at its rim
					const int wx = ((x % side) + side) % side, wy = ((y % side) + side) % side;
					lit[(size_t)wy * side + wx] = (1.1f - 0.25f * (dx + dy)) * (d > 0.7f ? 0.7f : 1.f);
				}
		}
	for (int p = 0; p < side * side; p++) {
		uint8_t *px = &out.rgba[(size_t)p * 4];
		if (lit[p] < 0) {
			px[3] = 0;
			continue;
		}
		for (int ch = 0; ch < 3; ch++)
			px[ch] = (uint8_t)std::clamp(std::lround(px[ch] * lit[p]), 0l, 255l);
		px[3] = 255;
	}
	return out;
}

} // namespace look
