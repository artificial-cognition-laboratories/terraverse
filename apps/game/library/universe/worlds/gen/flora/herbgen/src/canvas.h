// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/herbgen/herbgen.h"
#include <cstdint>
#include <vector>

namespace herbgen::detail {

// What a pixel is part of: shading reads where one part meets another
enum class Part : uint8_t { Empty, Stem, Leaf, Blade, Petal, Eye, Grain, Fruit, Root, Cap, Gill, Wood };

// The same numbers from the same herb on any machine: splitmix64
class Rng
{
public:
	explicit Rng(uint64_t seed) : m_s(seed) {}
	uint64_t next();
	float unit() { return (float)(next() >> 40) / (float)(1u << 24); } // [0, 1)
	float range(float lo, float hi) { return lo + (hi - lo) * unit(); }
	int below(int n) { return n <= 0 ? 0 : (int)(next() % (uint64_t)n); }

private:
	uint64_t m_s;
};
uint64_t hash(const std::string &s);

namespace colour {
uint32_t mix(uint32_t a, uint32_t b, float t);
uint32_t scale(uint32_t c, float f); // lighter over 1, darker under
} // namespace colour

/*
	A sprite being drawn: pixels from the ground up (y 0 the bottom row), each a part, a colour and which shape
	drew it (each line, curve, leaf or disc its own). Shapes are filled whole pixels, no blending; finish() shades
	it as pixel art is (lit from above, an edge darker where it meets air, another part or another shape, so two
	leaves of one green still read as two; a speck of grain) and turns it the right way up.
*/
class Canvas
{
public:
	Canvas(int width, int height) :
		m_w(width), m_h(height), m_part((size_t)width * height), m_rgb((size_t)width * height), m_shape((size_t)width * height) {}
	int width() const { return m_w; }
	int height() const { return m_h; }

	void plot(int x, int y, Part p, uint32_t c);
	bool filled(int x, int y) const;
	// a line `thick` pixels wide, tapering to `tip` at its end
	void line(float x0, float y0, float x1, float y1, float thick, float tip, Part p, uint32_t c);
	// a curve through a control point (a blade, a frond), as line() does
	void curve(float x0, float y0, float cx, float cy, float x1, float y1, float thick, float tip, Part p, uint32_t c);
	// a blade of grass: a curve a pixel wide with no elbows (a pixel only ever meets the next at a side or a corner,
	// never both), its colour running from its foot's to its tip's; two wide up to `wide` of its length
	struct Hair
	{
		float x0, y0, cx, cy, x1, y1; // its foot, its control point, its tip
		uint32_t foot, tip;
		float wide = 0; // 0..1
	};
	void hair(const Hair &h);
	void disc(float x, float y, float r, Part p, uint32_t c);
	void ellipse(float x, float y, float rx, float ry, Part p, uint32_t c);
	// a leaf of a kind from (x, y), `len` long toward `angle` (radians from straight up, clockwise), `wide` its
	// half-width over its length
	void leaf(Leaf kind, float x, float y, float angle, float len, float wide, uint32_t c);
	Image finish(uint64_t grain) const;

private:
	// the same, as part of the shape being drawn
	void stroke(float x0, float y0, float x1, float y1, float thick, float tip, Part p, uint32_t c);
	void fill(float x, float y, float rx, float ry, Part p, uint32_t c);

	int m_w, m_h;
	std::vector<Part> m_part;
	std::vector<uint32_t> m_rgb;
	std::vector<uint16_t> m_shape;
	uint16_t m_drawing = 0; // the shape being drawn
};

} // namespace herbgen::detail
