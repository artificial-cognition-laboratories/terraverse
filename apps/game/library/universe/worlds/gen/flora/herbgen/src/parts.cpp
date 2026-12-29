// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/herbgen/src/parts.h"
#include <algorithm>
#include <cmath>

namespace herbgen::detail::parts {

namespace {

constexpr float PI = 3.14159265f;
const uint32_t WHITE = 0xf4f2e8;

} // namespace

void bloom(Canvas &c, const Herb &h, float x, float y, float r, bool open)
{
	r = std::max(r, 1.f);
	if (!open) { // a bud: closed, its colour showing through green
		c.ellipse(x, y + r * 0.4f, std::max(1.f, r * 0.45f), std::max(1.f, r * 0.7f), Part::Petal, colour::mix(h.green, h.petal, 0.55f));
		return;
	}
	switch (h.bloom) {
	case Bloom::None:
		return;
	case Bloom::Disc:
		c.disc(x, y, r, Part::Petal, h.petal);
		c.disc(x, y, std::max(0.6f, r * 0.42f), Part::Eye, h.eye);
		return;
	case Bloom::Head: // a sunflower's: a broad eye ringed thin
		c.disc(x, y, r * 1.3f, Part::Petal, h.petal);
		c.disc(x, y, r * 0.8f, Part::Eye, h.eye);
		return;
	case Bloom::Cup: // a tulip's: a bowl, its rim in points
		c.ellipse(x, y + r * 0.5f, r * 0.8f, r * 0.9f, Part::Petal, h.petal);
		for (int k = -1; k <= 1; k++)
			c.line(x + k * r * 0.55f, y + r * 0.9f, x + k * r * 0.6f, y + r * 1.6f, 1.4f, 1, Part::Petal, h.petal);
		return;
	case Bloom::Bell: // hung down
		c.ellipse(x, y - r * 0.6f, r * 0.7f, r * 0.8f, Part::Petal, h.petal);
		c.line(x - r * 0.8f, y - r * 1.3f, x + r * 0.8f, y - r * 1.3f, 1, 1, Part::Petal, colour::scale(h.petal, 1.15f));
		return;
	case Bloom::Ball: // an allium's or clover's: a ball of florets
		c.disc(x, y + r * 0.6f, r, Part::Petal, h.petal);
		for (int k = 0; k < 5; k++)
			c.plot((int)(x + std::cos(k * 1.3f) * r * 0.5f), (int)(y + r * 0.6f + std::sin(k * 1.9f) * r * 0.5f), Part::Eye, colour::scale(h.petal, 1.25f));
		return;
	case Bloom::Star:
		for (int k = 0; k < 5; k++) {
			const float a = k * 2 * PI / 5;
			c.line(x, y, x + std::sin(a) * r, y + std::cos(a) * r, 1, 1, Part::Petal, h.petal);
		}
		c.plot((int)x, (int)y, Part::Eye, h.eye);
		return;
	case Bloom::Puff: // a clock gone to seed: a ring of white
		for (int k = 0; k < 14; k++) {
			const float a = k * 2 * PI / 14;
			c.plot((int)std::floor(x + std::sin(a) * r), (int)std::floor(y + r + std::cos(a) * r), Part::Petal, WHITE);
		}
		c.plot((int)x, (int)(y + r), Part::Eye, 0xb0a890);
		return;
	case Bloom::Spike: // a lavender's or lupin's: florets up the stem's top (the habit draws them along it)
		c.ellipse(x, y + r, std::max(1.f, r * 0.5f), r * 1.4f, Part::Petal, h.petal);
		return;
	}
}

void ear(Canvas &c, const Herb &h, float x, float y, float len, float lean, bool ripe, Rng &rng)
{
	const uint32_t col = ripe ? h.grain : colour::mix(h.green, h.grain, 0.25f);
	const float tx = x + std::sin(lean) * len, ty = y + std::cos(lean) * len;
	switch (h.ear) {
	case Ear::None:
		return;
	case Ear::Ear:
	case Ear::Awned:
		for (int i = 0; i <= (int)len; i++) {
			const float t = len > 0 ? i / len : 0, ex = x + (tx - x) * t, ey = y + (ty - y) * t;
			c.plot((int)std::floor(ex + ((i & 1) ? 0.6f : -0.6f)), (int)ey, Part::Grain, col);
			c.plot((int)std::floor(ex), (int)ey, Part::Grain, colour::scale(col, 0.9f));
			if (h.ear == Ear::Awned && (i & 1))
				c.line(ex, ey, ex + ((i & 2) ? 2.5f : -2.5f), ey + 3.5f, 1, 1, Part::Grain, colour::scale(col, 1.15f));
		}
		return;
	case Ear::Panicle: { // spikelets hung off a nodding stalk
		c.line(x, y, tx, ty, 1, 1, Part::Stem, colour::mix(h.stem, col, 0.5f));
		const int n = 3 + (int)(len / 2);
		for (int i = 0; i < n; i++) {
			const float t = 0.3f + 0.7f * i / n, bx = x + (tx - x) * t, by = y + (ty - y) * t;
			const float side = (i & 1) ? 1.f : -1.f, l = 2 + rng.range(0, 2.5f);
			c.line(bx, by, bx + side * l, by - l * 0.8f, 1, 1, Part::Stem, colour::mix(h.stem, col, 0.6f));
			c.plot((int)(bx + side * l), (int)(by - l * 0.8f), Part::Grain, col);
		}
		return;
	}
	case Ear::Plume: // soft, pale, bending
		for (int i = 0; i < (int)(len * 2.2f); i++) {
			const float t = rng.unit(), w = (1 - t) * 1.8f + 0.5f;
			c.plot((int)std::floor(x + (tx - x) * t + rng.range(-w, w)), (int)std::floor(y + (ty - y) * t + rng.range(-0.6f, 0.6f)),
					Part::Grain, colour::scale(col, rng.range(0.95f, 1.2f)));
		}
		return;
	case Ear::Cattail: { // a brown sausage, its spike above
		const float mid = 0.65f;
		c.line(x, y, x + (tx - x) * mid, y + (ty - y) * mid, 3.2f, 3, Part::Grain, ripe ? 0x6a4228 : colour::mix(h.green, 0x6a4228, 0.5f));
		c.line(x + (tx - x) * mid, y + (ty - y) * mid, tx, ty, 1, 1, Part::Stem, h.stem);
		return;
	}
	}
}

void fruit(Canvas &c, const Herb &h, float x, float y, float size, bool ripe, Rng &rng)
{
	const uint32_t col = ripe ? h.fruitColour : colour::mix(h.green, h.fruitColour, 0.15f);
	size *= ripe ? 1 : 0.7f;
	switch (h.fruit) {
	case Fruit::None:
		return;
	case Fruit::Berry:
		for (int k = 0; k < 3; k++)
			c.plot((int)(x + rng.range(-1.5f, 1.5f)), (int)(y + rng.range(-1.5f, 1)), Part::Fruit, col);
		c.plot((int)x, (int)y, Part::Fruit, colour::scale(col, 1.1f));
		return;
	case Fruit::Round:
		c.disc(x, y - size, std::max(1.f, size), Part::Fruit, col);
		c.plot((int)x, (int)y, Part::Stem, h.stem);
		return;
	case Fruit::Long:
		c.ellipse(x, y - size * 1.4f, std::max(1.f, size * 0.55f), std::max(1.5f, size * 1.4f), Part::Fruit, col);
		c.plot((int)x, (int)y, Part::Stem, h.stem);
		return;
	case Fruit::Pod:
		c.curve(x, y, x + size * 0.5f, y - size, x - size * 0.2f, y - size * 2.2f, 1.8f, 1, Part::Fruit, col);
		return;
	case Fruit::Gourd: { // sat on the ground, ribbed
		const float rx = std::max(1.5f, size * 1.4f), ry = std::max(1.f, size);
		c.ellipse(x, ry, rx, ry, Part::Fruit, col);
		for (float rib = -rx * 0.5f; rib <= rx * 0.5f; rib += std::max(2.f, rx * 0.5f))
			c.line(x + rib, 1, x + rib, ry * 1.8f, 1, 1, Part::Fruit, colour::scale(col, 0.82f));
		c.line(x, ry * 2, x + 1, ry * 2 + 1.5f, 1, 1, Part::Stem, h.stem);
		return;
	}
	case Fruit::Cob: // in its husk, its silk at the tip
		c.ellipse(x, y, std::max(1.f, size * 0.5f), std::max(1.5f, size * 1.3f), Part::Fruit, ripe ? colour::mix(h.green, h.dry, 0.6f) : h.green);
		if (ripe)
			c.line(x, y + size * 0.4f, x, y + size * 1.2f, 1, 1, Part::Grain, h.fruitColour);
		c.plot((int)x, (int)(y + size * 1.4f), Part::Grain, 0x8a5a30);
		return;
	}
}

void root(Canvas &c, const Herb &h, float x, float size)
{
	switch (h.root) {
	case Root::None:
	case Root::Tuber: // (under the ground)
		return;
	case Root::Taper:
		c.ellipse(x, 0.5f, std::max(1.f, size * 0.6f), 1.5f, Part::Root, h.rootColour);
		return;
	case Root::Globe:
		c.ellipse(x, 0.5f, std::max(1.5f, size), std::max(1.f, size * 0.8f), Part::Root, h.rootColour);
		return;
	case Root::Bulb:
		c.ellipse(x, 0.5f, std::max(1.5f, size * 0.9f), std::max(1.f, size * 1.1f), Part::Root, h.rootColour);
		c.line(x, size, x, size * 2 + 1, 1.5f, 1, Part::Root, colour::mix(h.rootColour, h.green, 0.5f));
		return;
	}
}

void mushroom(Canvas &c, const Herb &h, float x, float tall, float wide, Rng &rng)
{
	const uint32_t flesh = colour::mix(h.stem, 0xf0e8d8, 0.5f);
	if (h.cap == Cap::Ball) { // a puffball: no stem, a ball on the ground
		c.ellipse(x, wide * 0.8f, wide, wide * 0.85f, Part::Cap, h.capColour);
		return;
	}
	const float sw = std::max(1.f, wide * 0.3f);
	c.line(x, 0, x, tall, sw * 2, sw * 1.6f, Part::Stem, h.stem);
	switch (h.cap) {
	case Cap::Dome:
		c.ellipse(x, tall, wide, wide * 0.7f, Part::Cap, h.capColour);
		c.line(x - wide * 0.8f, tall, x + wide * 0.8f, tall, 1, 1, Part::Gill, colour::scale(flesh, 0.85f));
		break;
	case Cap::Flat:
		c.ellipse(x, tall + 1, wide * 1.1f, std::max(1.f, wide * 0.35f), Part::Cap, h.capColour);
		c.line(x - wide, tall, x + wide, tall, 1, 1, Part::Gill, colour::scale(flesh, 0.85f));
		break;
	case Cap::Funnel: // a chanterelle's: widening up, hollow on top
		for (float t = 0; t <= 1; t += 0.2f)
			c.line(x - sw - wide * t, tall - 2 + t * 3, x + sw + wide * t, tall - 2 + t * 3, 1, 1, Part::Cap, colour::scale(h.capColour, 0.95f + t * 0.1f));
		break;
	case Cap::Cone: // an ink cap's: a tall bell
		c.ellipse(x, tall + wide * 0.5f, wide * 0.6f, wide * 1.2f, Part::Cap, h.capColour);
		break;
	case Cap::Ball:
		break;
	}
	if (h.spots)
		for (int k = 0; k < (int)(wide * 1.5f); k++)
			c.plot((int)std::floor(x + rng.range(-wide * 0.7f, wide * 0.7f)), (int)std::floor(tall + rng.range(0.f, wide * 0.6f)), Part::Eye, h.spots);
}

void arch(Canvas &c, const Herb &h, const Arch &a, uint32_t green, Rng &rng)
{
	const float len = std::hypot(a.cx - a.x0, a.cy - a.y0) * 0.8f + std::hypot(a.x1 - a.cx, a.y1 - a.cy) * 0.8f;
	const float most = std::clamp(len * (0.07f + 0.09f * h.leafSize), 1.f, 4.5f);
	const int n = std::max(3, (int)(len / (most > 3 ? 3.f : 2.3f)));
	for (int i = 1; i <= n; i++) {
		const float t = (float)i / (n + 1), u = 1 - t;
		const float x = u * u * a.x0 + 2 * u * t * a.cx + t * t * a.x1, y = u * u * a.y0 + 2 * u * t * a.cy + t * t * a.y1;
		const float along = std::atan2(2 * u * (a.cx - a.x0) + 2 * t * (a.x1 - a.cx), 2 * u * (a.cy - a.y0) + 2 * t * (a.y1 - a.cy));
		// (bare at its foot, longest a third up)
		const float l = most * std::min(1.f, t * 3.2f) * std::pow(u, 0.6f) * rng.range(0.85f, 1.1f);
		if (l < 0.6f)
			continue;
		const uint32_t g = colour::scale(colour::mix(green, h.dry, 0.1f * t), (0.82f + 0.3f * t) * rng.range(0.93f, 1.07f));
		for (const float side : { -1.f, 1.f }) {
			const float la = along + side * 1.2f;
			c.hair({ .x0 = x, .y0 = y, .cx = x + std::sin(la) * l * 0.5f, .cy = y + std::cos(la) * l * 0.5f, .x1 = x + std::sin(la) * l,
				.y1 = y + std::cos(la) * l - l * 0.25f, .foot = colour::scale(g, 0.85f), .tip = colour::scale(g, 1.08f) });
		}
	}
	c.hair({ .x0 = a.x0, .y0 = a.y0, .cx = a.cx, .cy = a.cy, .x1 = a.x1, .y1 = a.y1, .foot = colour::scale(green, 0.5f), .tip = colour::scale(green, 1.02f) });
}

void frond(Canvas &c, const Herb &h, float x, float y, float angle, float len, float bow, uint32_t green, Rng &rng)
{
	// up along its angle, then arching out and over by its bow
	const float side = angle < 0 ? -1.f : 1.f, out = angle + side * std::abs(bow) * 2.2f;
	const float mx = x + std::sin(angle) * len * 0.62f, my = y + std::cos(angle) * len * 0.62f;
	const float ex = mx + std::sin(out) * len * 0.45f, ey = my + std::cos(out) * len * 0.45f;
	c.curve(x, y, mx, my, ex, ey, 1, 1, Part::Stem, colour::scale(green, 0.8f));
	const bool fern = h.leaf == Leaf::Frond;
	const int n = std::max(2, (int)(len / (fern ? 2.f : 4.5f)));
	for (int i = 1; i < n; i++) {
		const float t = (float)i / n, a = (1 - t) * (1 - t), b = 2 * (1 - t) * t, d = t * t;
		const float px = a * x + b * mx + d * ex, py = a * y + b * my + d * ey;
		const float l = fern ? ((1 - t) * 0.9f + 0.15f) * len * (0.1f + 0.18f * h.leafSize) : len * (0.2f + 0.2f * h.leafSize);
		const uint32_t g = colour::scale(green, rng.range(0.92f, 1.08f));
		const float along = std::atan2(2 * (1 - t) * (mx - x) + 2 * t * (ex - mx), 2 * (1 - t) * (my - y) + 2 * t * (ey - my));
		for (const float side : { -1.f, 1.f }) {
			const float la = along + side * (fern ? 1.15f : 0.75f);
			if (fern)
				c.line(px, py, px + std::sin(la) * l, py + std::cos(la) * l - l * 0.3f, 1, 1, Part::Leaf, g);
			else
				c.leaf(Leaf::Oval, px, py, la, l, 0.7f, g);
		}
	}
	if (!fern)
		c.leaf(Leaf::Oval, ex, ey, angle, len * (0.15f + 0.2f * h.leafSize), 0.7f, green);
}

} // namespace herbgen::detail::parts
