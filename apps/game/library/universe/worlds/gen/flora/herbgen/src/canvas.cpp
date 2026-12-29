// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/herbgen/src/canvas.h"
#include <algorithm>
#include <cmath>

namespace herbgen::detail {

namespace {

// Whether a point in a leaf's own frame (u along it 0..1, v across in its lengths) is inside a leaf of the kind
bool inLeaf(Leaf kind, float u, float v, float wide);

} // namespace

uint64_t Rng::next()
{
	uint64_t z = (m_s += 0x9e3779b97f4a7c15ull);
	z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
	z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
	return z ^ (z >> 31);
}

uint64_t hash(const std::string &s)
{
	uint64_t h = 1469598103934665603ull;
	for (const char ch : s)
		h = (h ^ (uint8_t)ch) * 1099511628211ull;
	return h;
}

namespace colour {

uint32_t mix(uint32_t a, uint32_t b, float t)
{
	t = std::clamp(t, 0.f, 1.f);
	uint32_t out = 0;
	for (int s = 0; s <= 16; s += 8) {
		const float x = (float)(a >> s & 255) * (1 - t) + (float)(b >> s & 255) * t;
		out |= (uint32_t)std::lround(x) << s;
	}
	return out;
}

uint32_t scale(uint32_t c, float f)
{
	uint32_t out = 0;
	for (int s = 0; s <= 16; s += 8) {
		const float x = (float)(c >> s & 255);
		const float y = f >= 1 ? x + (255 - x) * (f - 1) : x * f;
		out |= (uint32_t)std::clamp((int)std::lround(y), 0, 255) << s;
	}
	return out;
}

} // namespace colour

void Canvas::plot(int x, int y, Part p, uint32_t c)
{
	if (x < 0 || y < 0 || x >= m_w || y >= m_h)
		return;
	m_part[(size_t)y * m_w + x] = p;
	m_rgb[(size_t)y * m_w + x] = c;
	m_shape[(size_t)y * m_w + x] = m_drawing;
}

bool Canvas::filled(int x, int y) const
{
	return x >= 0 && y >= 0 && x < m_w && y < m_h && m_part[(size_t)y * m_w + x] != Part::Empty;
}

void Canvas::line(float x0, float y0, float x1, float y1, float thick, float tip, Part p, uint32_t c)
{
	m_drawing++;
	stroke(x0, y0, x1, y1, thick, tip, p, c);
}

void Canvas::stroke(float x0, float y0, float x1, float y1, float thick, float tip, Part p, uint32_t c)
{
	const float len = std::hypot(x1 - x0, y1 - y0);
	const int steps = std::max(1, (int)std::ceil(len * 2));
	for (int i = 0; i <= steps; i++) {
		const float t = (float)i / steps, w = thick + (tip - thick) * t;
		const float x = x0 + (x1 - x0) * t, y = y0 + (y1 - y0) * t;
		if (w <= 1.25f)
			plot((int)std::floor(x), (int)std::floor(y), p, c);
		else
			fill(x, y, w / 2, w / 2, p, c);
	}
}

void Canvas::curve(float x0, float y0, float cx, float cy, float x1, float y1, float thick, float tip, Part p, uint32_t c)
{
	m_drawing++;
	const int n = std::max(2, (int)(std::hypot(x1 - x0, y1 - y0) / 2));
	float px = x0, py = y0;
	for (int i = 1; i <= n; i++) {
		const float t = (float)i / n, a = (1 - t) * (1 - t), b = 2 * (1 - t) * t, d = t * t;
		const float x = a * x0 + b * cx + d * x1, y = a * y0 + b * cy + d * y1;
		const float t0 = (float)(i - 1) / n;
		stroke(px, py, x, y, thick + (tip - thick) * t0, thick + (tip - thick) * t, p, c);
		px = x;
		py = y;
	}
}

void Canvas::hair(const Hair &h)
{
	m_drawing++;
	struct At { int x, y; };
	std::vector<At> path;
	const int steps = std::max(2, (int)std::ceil((std::hypot(h.cx - h.x0, h.cy - h.y0) + std::hypot(h.x1 - h.cx, h.y1 - h.cy)) * 3));
	for (int i = 0; i <= steps; i++) {
		const float t = (float)i / steps, a = (1 - t) * (1 - t), b = 2 * (1 - t) * t, d = t * t;
		const At p{ (int)std::floor(a * h.x0 + b * h.cx + d * h.x1), (int)std::floor(a * h.y0 + b * h.cy + d * h.y1) };
		if (!path.empty() && path.back().x == p.x && path.back().y == p.y)
			continue;
		// (the last an elbow, if the one before it touches this at a corner)
		if (path.size() > 1 && std::abs(path[path.size() - 2].x - p.x) == 1 && std::abs(path[path.size() - 2].y - p.y) == 1)
			path.pop_back();
		path.push_back(p);
	}
	for (size_t i = 0; i < path.size(); i++) {
		const float t = path.size() > 1 ? (float)i / (path.size() - 1) : 0;
		const uint32_t c = colour::mix(h.foot, h.tip, t);
		plot(path[i].x, path[i].y, Part::Blade, c);
		if (t < h.wide)
			plot(path[i].x + 1, path[i].y, Part::Blade, colour::scale(c, 0.86f));
	}
}

void Canvas::disc(float x, float y, float r, Part p, uint32_t c)
{
	ellipse(x, y, r, r, p, c);
}

void Canvas::ellipse(float x, float y, float rx, float ry, Part p, uint32_t c)
{
	m_drawing++;
	fill(x, y, rx, ry, p, c);
}

void Canvas::fill(float x, float y, float rx, float ry, Part p, uint32_t c)
{
	rx = std::max(rx, 0.5f);
	ry = std::max(ry, 0.5f);
	for (int py = (int)std::floor(y - ry); py <= (int)std::ceil(y + ry); py++)
		for (int px = (int)std::floor(x - rx); px <= (int)std::ceil(x + rx); px++) {
			const float dx = (px + 0.5f - x) / rx, dy = (py + 0.5f - y) / ry;
			if (dx * dx + dy * dy <= 1.f)
				plot(px, py, p, c);
		}
}

void Canvas::leaf(Leaf kind, float x, float y, float angle, float len, float wide, uint32_t c)
{
	m_drawing++;
	if (len < 1)
		return plot((int)x, (int)y, Part::Leaf, c);
	const float ux = std::sin(angle), uy = std::cos(angle); // along
	const float reach = len * (1 + wide);
	for (int py = (int)std::floor(y - reach); py <= (int)std::ceil(y + reach); py++)
		for (int px = (int)std::floor(x - reach); px <= (int)std::ceil(x + reach); px++) {
			const float dx = px + 0.5f - x, dy = py + 0.5f - y;
			const float u = (dx * ux + dy * uy) / len, v = (dx * uy - dy * ux) / len;
			if (inLeaf(kind, u, v, wide))
				plot(px, py, Part::Leaf, c);
		}
	// a big one's midrib and veins, darker, in the leaf
	if (len >= 6 && kind != Leaf::Needle && kind != Leaf::Blade) {
		const uint32_t vein = colour::scale(c, 0.82f);
		stroke(x, y, x + ux * len * 0.85f, y + uy * len * 0.85f, 1, 1, Part::Leaf, vein);
		if (len >= 10)
			for (float t = 0.25f; t < 0.8f; t += 3.5f / len)
				for (const float side : { -1.f, 1.f }) {
					const float bx = x + ux * len * t, by = y + uy * len * t, a = std::atan2(ux, uy) + side * 0.8f;
					const float l = len * wide * 0.3f * std::sin(3.1416f * t);
					for (float d = 1; d < l; d += 1) {
						const int px = (int)std::floor(bx + std::sin(a) * d), py = (int)std::floor(by + std::cos(a) * d);
						if (filled(px, py))
							m_rgb[(size_t)py * m_w + px] = vein;
					}
				}
	}
}

Image Canvas::finish(uint64_t grain) const
{
	Image out{ m_w, m_h, std::vector<uint8_t>((size_t)m_w * m_h * 4) };
	const auto part = [&](int x, int y) { return x < 0 || y < 0 || x >= m_w || y >= m_h ? Part::Empty : m_part[(size_t)y * m_w + x]; };
	// another shape, or another part: an edge
	const auto other = [&](int x, int y, int nx, int ny) {
		return part(nx, ny) != part(x, y) || m_shape[(size_t)ny * m_w + nx] != m_shape[(size_t)y * m_w + x];
	};
	for (int y = 0; y < m_h; y++)
		for (int x = 0; x < m_w; x++) {
			const Part p = part(x, y);
			if (p == Part::Empty)
				continue;
			float f = 1;
			if (p != Part::Blade) { // (a blade's a pixel wide, all edge: its light is its own colour's, foot to tip)
				if (part(x, y + 1) == Part::Empty || (y + 1 < m_h && other(x, y, x, y + 1)))
					f *= 1.16f; // lit from above
				if (part(x, y - 1) == Part::Empty || (y > 0 && other(x, y, x, y - 1)))
					f *= 0.8f;
				if (part(x - 1, y) == Part::Empty || part(x + 1, y) == Part::Empty)
					f *= 0.9f;
				else if ((x > 0 && other(x, y, x - 1, y)) || (x + 1 < m_w && other(x, y, x + 1, y)))
					f *= 0.86f;
				if (p == Part::Leaf || p == Part::Stem) // shade at its foot, as in a sward
					f *= 0.72f + 0.28f * std::min(1.f, (float)y / std::max(1, m_h / 2));
			}
			Rng speck(grain ^ ((uint64_t)x * 73856093u) ^ ((uint64_t)y * 19349663u));
			f *= 0.95f + 0.1f * speck.unit();
			const uint32_t c = colour::scale(m_rgb[(size_t)y * m_w + x], f);
			uint8_t *o = &out.rgba[((size_t)(m_h - 1 - y) * m_w + x) * 4];
			o[0] = c >> 16 & 255;
			o[1] = c >> 8 & 255;
			o[2] = c & 255;
			o[3] = 255;
		}
	return out;
}

namespace {

bool inLeaf(Leaf kind, float u, float v, float wide)
{
	if (u < 0 || u > 1)
		return false;
	const float a = std::abs(v);
	constexpr float PI = 3.14159265f;
	switch (kind) {
	case Leaf::Blade:
		return a <= wide * 0.35f * (1 - u) + 0.02f;
	case Leaf::Needle:
		return a <= 0.04f;
	case Leaf::Oval:
		return a <= wide * 0.5f * std::sin(PI * u);
	case Leaf::Round: {
		const float du = u - 0.5f;
		return du * du + v * v <= 0.25f * (0.4f + wide);
	}
	case Leaf::Heart:
		return a <= wide * 0.6f * std::sin(PI * std::pow(u, 0.7f)) * (1 - 0.35f * std::max(0.f, 0.15f - u) / 0.15f);
	case Leaf::Lobed:
		return a <= wide * 0.55f * std::sin(PI * u) * (0.7f + 0.3f * std::cos(u * 6 * PI));
	case Leaf::Broad:
		return a <= wide * 0.7f * std::sin(PI * std::pow(u, 0.8f));
	case Leaf::Frond:
	case Leaf::Compound: // (leaflets drawn by the habit; alone, a thin oval)
		return a <= wide * 0.3f * std::sin(PI * u);
	}
	return false;
}

} // namespace

} // namespace herbgen::detail
