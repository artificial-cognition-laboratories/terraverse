// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/matter/look/look.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// What the painter's steps share: the fine canvas a tile is painted on, and the seeded noise they paint with.
namespace look::detail {

struct Rgb
{
	float r = 0, g = 0, b = 0;
};

// The tile painted at size × samples: colour, height (for shading) and how glossy each pixel is
struct Canvas
{
	int m = 0;
	std::vector<Rgb> colour;
	std::vector<float> height;
	std::vector<float> gloss; // lustre: lights where the surface faces the light
	std::vector<float> spot;  // a highlight painted in (a crystal's glint)
	std::vector<float> rim;   // an inclusion's edge, darkened by the style's outline
	std::vector<float> alpha; // 1 opaque: only a clear material lets light through

	explicit Canvas(int side) :
		m(side), colour(side * side), height(side * side, 0.f), gloss(side * side, 0.f), spot(side * side, 0.f),
		rim(side * side, 0.f), alpha(side * side, 1.f)
	{}
	// Mark how near an inclusion's edge a pixel is (0 centre .. 1 edge): only the outer part darkens
	void rim_mark(int p, float edge) { rim[p] = std::clamp((edge - 0.72f) / 0.28f, 0.f, 1.f); }
	// The pixel at (x, y), wrapped: a tile repeats
	int at(int x, int y) const { return ((y % m + m) % m) * m + ((x % m + m) % m); }
};

// Sizes as drawn: a size in mm to fine pixels, by the style
struct Scale
{
	const Style &style;
	int m;            // fine pixels a side
	float per_px;     // fine pixels to one of the tile's pixels at 16 a side
	float grain(float mm) const { return style.grain_px * per_px * std::pow(mm, style.grain_power); }
	float inclusion(float mm) const { return style.inclusion_px * per_px * std::pow(mm, style.inclusion_power); }
};

// Seeded noise: integer hashes, so a tile is the same everywhere
namespace noise {

inline uint32_t hash(uint32_t a, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0)
{
	uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
	h ^= (c + 0x165667B1u) * 0xC2B2AE3Du;
	h ^= (d + 0x27D4EB2Fu) * 0x9E3779B1u;
	h ^= h >> 15;
	h *= 0x2C1B3C6Du;
	h ^= h >> 12;
	h *= 0x297A2D39u;
	h ^= h >> 15;
	return h;
}

// [0, 1)
inline float unit(uint32_t h) { return (h >> 8) * (1.f / 16777216.f); }

// Smooth value noise that repeats every `period` lattice cells; x, y in cells
inline float periodic(float x, float y, int period, uint32_t seed)
{
	const int x0 = (int)std::floor(x), y0 = (int)std::floor(y);
	const float fx = x - x0, fy = y - y0;
	const auto v = [&](int i, int j) {
		return unit(hash(((i % period) + period) % period, ((j % period) + period) % period, seed));
	};
	const float sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
	const float a = v(x0, y0) + (v(x0 + 1, y0) - v(x0, y0)) * sx;
	const float b = v(x0, y0 + 1) + (v(x0 + 1, y0 + 1) - v(x0, y0 + 1)) * sx;
	return a + (b - a) * sy;
}

// Smooth value noise through the world (not repeating); x, y, z in lattice cells
inline float space(float x, float y, float z, uint32_t seed)
{
	const int x0 = (int)std::floor(x), y0 = (int)std::floor(y), z0 = (int)std::floor(z);
	const float fx = x - x0, fy = y - y0, fz = z - z0;
	const float sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy), sz = fz * fz * (3 - 2 * fz);
	const auto v = [&](int i, int j, int k) { return unit(hash((uint32_t)i, (uint32_t)j, (uint32_t)k, seed)); };
	const auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
	const auto plane = [&](int k) {
		return lerp(lerp(v(x0, y0, k), v(x0 + 1, y0, k), sx), lerp(v(x0, y0 + 1, k), v(x0 + 1, y0 + 1, k), sx), sy);
	};
	return lerp(plane(z0), plane(z0 + 1), sz);
}

} // namespace noise

// Colour arithmetic
namespace colours {

inline Rgb rgb(uint32_t c)
{
	return { ((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f };
}
inline float luma(Rgb c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b; }
inline Rgb mix(Rgb a, Rgb b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
inline Rgb scale(Rgb a, float k) { return { a.r * k, a.g * k, a.b * k }; }
// A grain's own colour: its mineral's, wandered in brightness by `amount` and a little in hue
inline Rgb vary(Rgb c, float amount, uint32_t h)
{
	const float k = 1 + amount * (noise::unit(h) * 2 - 1);
	const float hue = amount * 0.35f * (noise::unit(h * 31u + 7) * 2 - 1);
	return { c.r * k * (1 + hue), c.g * k, c.b * k * (1 - hue) };
}

} // namespace colours

// How strongly each lustre shines: its gloss, and its glint as a crystal
struct Shine
{
	float gloss, glint;
};
inline constexpr Shine SHINE[] = {
	{ 0.0f, 0.0f },   // Dull
	{ 0.0f, 0.0f },   // Earthy
	{ 0.35f, 0.6f },  // Vitreous
	{ 0.3f, 0.45f },  // Resinous
	{ 0.4f, 0.3f },   // Pearly
	{ 0.25f, 0.25f }, // Waxy
	{ 0.8f, 1.0f },   // Metallic
	{ 0.6f, 1.0f },   // Adamantine
};
inline Shine shine(Lustre l) { return SHINE[(int)l]; }

// The painter's steps, in the order paint() runs them
void matrix(Canvas &canvas, const Material &material, const Scale &scale, uint32_t seed);
// The matrix's minerals, darkest first, each with its share of the volume running up to 1
struct Pick
{
	std::vector<const Mineral *> minerals;
	std::vector<float> upto, volume;
	Rgb mean;
	const Mineral &at(float u) const;
	// The blend, its minerals weighed by tint^power: what's seen through is ruled by what absorbs
	Rgb blend(float power) const;
};
Pick picks(const Material &material);

// The fabrics that aren't grains of rock (fabrics.cpp), each painting the whole fine canvas
void loose(Canvas &canvas, const Pick &pick, float grain, uint32_t seed);
void fibrous(Canvas &canvas, const Pick &pick, uint32_t seed);
void fired(Canvas &canvas, const Pick &pick, uint32_t seed);
void metal(Canvas &canvas, const Pick &pick, uint32_t seed);
void clear(Canvas &canvas, const Pick &pick, uint32_t seed);
void vesicular(Canvas &canvas, const Pick &pick, float grain, uint32_t seed);

// On the tile's own pixels (canvas.m is the tile's size), after the rock's lit and brought down
void inclusions(Canvas &canvas, const Material &material, const Scale &scale, uint32_t seed, const Place &place);
void veins(Canvas &canvas, const Material &material, const Scale &scale, uint32_t seed, const Place &place);

// The share of the whole's volume each inclusion takes, from shares by mass
std::vector<float> volumes(const Material &material);

// Crystals on the tile's pixels: each pixel one belongs to, lit as a facet, then a dark rim round them all
struct Crystals
{
	Canvas &canvas;
	std::vector<int8_t> owner; // which crystal a pixel is, -1 none
	std::vector<float> light;  // its facet's brightness
	explicit Crystals(Canvas &c) : canvas(c), owner(c.m * c.m, -1), light(c.m * c.m, 1.f) {}
	// A pixel of a mineral, its facet lit by how it faces the light (-1 shadowed .. 1 lit); `glint` a highlight
	void put(int x, int y, const Mineral &mineral, float facing, bool glint, uint32_t seed);
	// Rims: the pixels beside a crystal that aren't one, darkened
	void rim(float outline);
};

} // namespace look::detail
