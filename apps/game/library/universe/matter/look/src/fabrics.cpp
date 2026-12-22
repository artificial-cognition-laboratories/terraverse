// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/look/src/canvas.h"
#include <algorithm>
#include <cmath>
#include <numbers>

/*
	The fabrics that aren't rock's interlocking grains, each painting the whole fine canvas from the blend's
	minerals: loose ground (grains with shadowed gaps, or clods and cracks when it's clay-fine), fibres (wood,
	peat), fired clay, metal, clear glass (light through it: alpha), and rock full of holes (pumice, slag).
	Each wraps at the tile's edges, as the rock fabrics do.
*/
namespace look::detail {

namespace {

constexpr float TAU = 2 * std::numbers::pi_v<float>;

// The nearest of a wrapped grid of jittered points (cells a side), at fine pixel (x, y): distances in cells
struct Near
{
	uint32_t cell;
	float f1, f2;
	float dx, dy; // from the point to (x, y), in cells
};
Near near(float x, float y, int cells, int m, uint32_t seed);

// A pixel of a mineral picked by u, varied by its cell
Rgb grainOf(const Pick &pick, float u, uint32_t cell);

void set(Canvas &canvas, int x, int y, Rgb colour, float height, float gloss)
{
	const int p = canvas.at(x, y);
	canvas.colour[p] = colour;
	canvas.height[p] = height;
	canvas.gloss[p] = gloss;
}

} // namespace

void loose(Canvas &canvas, const Pick &pick, float grain, uint32_t seed)
{
	const int m = canvas.m;
	// clay-fine: what's seen is clods, the size of a few pixels, split by cracks
	const bool clods = grain < 1.2f;
	const int cells = std::clamp((int)std::lround(m / (clods ? 5.f : std::max(grain, 1.f))), 1, m);
	for (int y = 0; y < m; y++)
		for (int x = 0; x < m; x++) {
			const Near n = near(x + 0.5f, y + 0.5f, cells, m, seed);
			if (clods) {
				const float crack = n.f2 - n.f1;
				Rgb c = colours::vary(pick.mean, 0.1f, n.cell);
				c = colours::mix(c, grainOf(pick, noise::unit(noise::hash(x, y, seed, 5)), n.cell), 0.25f);
				const bool gap = crack < 0.08f;
				set(canvas, x, y, gap ? colours::scale(c, 0.6f) : c, gap ? 0 : 0.35f * std::min(1.f, crack * 3), 0);
				continue;
			}
			// a grain, round, with the dark between them
			const bool in = n.f1 < 0.42f;
			const Rgb c = in ? grainOf(pick, noise::unit(n.cell), n.cell)
			                 : colours::scale(colours::vary(pick.mean, 0.1f, noise::hash(x, y, seed, 6)), 0.45f);
			set(canvas, x, y, c, in ? 0.6f * (1 - n.f1 / 0.42f) : 0, in ? 0.2f : 0);
		}
}

void fibrous(Canvas &canvas, const Pick &pick, uint32_t seed)
{
	const int m = canvas.m;
	for (int y = 0; y < m; y++)
		for (int x = 0; x < m; x++) {
			// fibres run across: long in x, thin in y, wandering
			const float warp = noise::periodic(x * 2.f / m, y * 2.f / m, 2, seed) - 0.5f;
			const float along = noise::periodic(x * 2.f / m, y * 24.f / m + warp * 6, 24, seed + 1);
			const float streak = noise::periodic(x * 4.f / m, y * 48.f / m + warp * 10, 48, seed + 2);
			const Rgb c = colours::mix(grainOf(pick, along, (uint32_t)(along * 977)), pick.mean, 0.35f);
			const float dark = streak < 0.3f ? 0.72f : 1.f;
			set(canvas, x, y, colours::scale(c, dark * (0.9f + 0.2f * along)), 0.3f * streak, 0.05f);
		}
}

void fired(Canvas &canvas, const Pick &pick, uint32_t seed)
{
	const int m = canvas.m;
	for (int y = 0; y < m; y++)
		for (int x = 0; x < m; x++) {
			const float mottle = noise::periodic(x * 4.f / m, y * 4.f / m, 4, seed);
			const uint32_t h = noise::hash(x, y, seed, 7);
			// grog and sand: a few specks, lighter or darker
			const float u = noise::unit(h);
			// fired, the iron's oxide colours it all, out of proportion to its share
			Rgb c = colours::scale(pick.blend(1.6f), 0.9f + 0.2f * mottle);
			if (u < 0.04f)
				c = colours::scale(c, noise::unit(h * 3u) < 0.5f ? 0.75f : 1.2f);
			set(canvas, x, y, c, 0.15f * mottle, 0.05f);
		}
}

void metal(Canvas &canvas, const Pick &pick, uint32_t seed)
{
	const int m = canvas.m;
	const Rgb body = pick.blend(1);
	for (int y = 0; y < m; y++)
		for (int x = 0; x < m; x++) {
			// brushed along x, and a broad sheen across the diagonal
			const float brush = noise::periodic(x * 2.f / m, y * 32.f / m, 32, seed);
			const float sheen = 0.5f + 0.5f * std::cos(TAU * ((x + y + 0.5f) / m)); // wraps: whole waves a tile
			const Rgb c = colours::scale(body, 0.8f + 0.12f * brush + 0.25f * sheen);
			set(canvas, x, y, c, 0.05f * brush, 0.9f);
			canvas.spot[canvas.at(x, y)] = 0.12f * sheen * sheen;
		}
}

void clear(Canvas &canvas, const Pick &pick, uint32_t seed)
{
	const int m = canvas.m;
	const Rgb body = pick.blend(3);
	for (int y = 0; y < m; y++)
		for (int x = 0; x < m; x++) {
			// a pane: its body faint, its edges where light runs along it, a streak of reflection
			const float edge = std::min({ x + 0.5f, y + 0.5f, m - x - 0.5f, m - y - 0.5f }) / (m / 16.f);
			const float rim = std::clamp(1.5f - edge, 0.f, 1.f);
			const float d = std::fabs(std::fmod((float)(x + y) + m * 2.f, m * 0.7f) - m * 0.2f) / m;
			const float streak = std::clamp(1 - d * 18, 0.f, 1.f) * (x > y ? 0.7f : 0.4f);
			const int p = canvas.at(x, y);
			set(canvas, x, y, colours::mix(body, { 1, 1, 1 }, 0.25f * rim + 0.5f * streak), 0, 0.6f);
			canvas.alpha[p] = std::clamp(0.28f + 0.6f * rim + 0.5f * streak, 0.f, 1.f);
		}
	(void)seed;
}

void vesicular(Canvas &canvas, const Pick &pick, float grain, uint32_t seed)
{
	const int m = canvas.m;
	// holes a few pixels across at least, so they're seen
	const int cells = std::clamp((int)std::lround(m / std::max(m / 6.f, grain * 3)), 1, m);
	for (int y = 0; y < m; y++)
		for (int x = 0; x < m; x++) {
			const Near n = near(x + 0.5f, y + 0.5f, cells, m, seed);
			const float r = 0.25f + 0.2f * noise::unit(n.cell); // each hole its own size
			Rgb c = colours::vary(pick.blend(2), 0.08f, noise::hash(x, y, seed, 8));
			float h = 0.5f;
			if (n.f1 < r) {
				// a hole: dark inside, its far wall (lower right) lit
				const float lit = std::clamp((n.dx + n.dy) / (r * 1.4f), -1.f, 1.f);
				c = colours::scale(c, 0.35f + 0.35f * std::max(0.f, lit));
				h = 0;
			}
			set(canvas, x, y, c, h, 0.15f);
		}
}

namespace {

Near near(float x, float y, int cells, int m, uint32_t seed)
{
	const float u = x * cells / m, v = y * cells / m;
	const int i0 = (int)std::floor(u), j0 = (int)std::floor(v);
	Near n{ 0, 1e9f, 1e9f, 0, 0 };
	for (int dj = -1; dj <= 1; dj++)
		for (int di = -1; di <= 1; di++) {
			const int i = i0 + di, j = j0 + dj;
			const int wi = ((i % cells) + cells) % cells, wj = ((j % cells) + cells) % cells;
			const uint32_t h = noise::hash(wi, wj, seed, 4);
			const float px = i + 0.15f + 0.7f * noise::unit(h), py = j + 0.15f + 0.7f * noise::unit(h * 7u + 3);
			const float d = std::hypot(px - u, py - v);
			if (d < n.f1) {
				n.f2 = n.f1;
				n = { h, d, n.f2, u - px, v - py };
			} else if (d < n.f2) {
				n.f2 = d;
			}
		}
	return n;
}

Rgb grainOf(const Pick &pick, float u, uint32_t cell)
{
	const Mineral &min = pick.at(std::clamp(u, 0.f, 0.999f));
	return colours::vary(colours::rgb(min.colour), min.vary, cell);
}

} // namespace

} // namespace look::detail
