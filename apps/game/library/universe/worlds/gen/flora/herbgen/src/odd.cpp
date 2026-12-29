// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/herbgen/src/habits.h"
#include "library/universe/worlds/gen/flora/herbgen/src/parts.h"
#include <algorithm>
#include <cmath>

// The habits that aren't a soft stem standing: climbers on a stake, sprawlers, mushrooms, mosses and lichens, water
// lilies, saplings, cacti
namespace herbgen::detail {

namespace {

const uint32_t STAKE = 0x8a6a42, SPINE = 0xe8e0c0;

} // namespace

void seedling(Sketch &k)
{
	const float tall = std::min(k.top, 3 + k.h.leafSize * 3);
	k.c.line(k.cx, 0, k.cx, tall, 1, 1, Part::Stem, colour::mix(k.h.stem, k.h.green, 0.5f));
	for (const float side : { -1.f, 1.f })
		k.c.leaf(Leaf::Oval, k.cx, tall, side * 1.1f, 2.5f + k.h.leafSize, 0.8f, colour::scale(k.h.green, 1.08f));
	if (k.top > 8) // its first true leaf
		k.c.leaf(k.h.leaf == Leaf::Blade || k.h.leaf == Leaf::Needle ? Leaf::Oval : k.h.leaf, k.cx, tall, 0.2f, 3 + k.h.leafSize * 2, 0.6f, k.h.green);
}

void vine(Sketch &k)
{
	k.c.line(k.cx, 0, k.cx, k.c.height() - 1, 2, 2, Part::Wood, STAKE);
	const float wind = k.rng.range(0, 6.28f);
	float px = k.cx, py = 0;
	int j = 0;
	std::vector<std::pair<float, float>> nodes;
	for (float y = 1; y <= k.top; y += 1) {
		const float x = k.cx + std::sin(y * 0.3f + wind) * 3.5f;
		k.c.line(px, py, x, y, 1, 1, Part::Stem, k.h.stem);
		px = x;
		py = y;
		if ((int)y % std::max(2, (int)(6 - k.h.leaves * 4)) == 0) {
			const float side = j++ & 1 ? 1.f : -1.f;
			leafOf(k, x, y, side * k.rng.range(0.8f, 1.5f), 3 + k.h.leafSize * 7, greenOf(k));
			nodes.push_back({ x + side * 2, y });
		}
	}
	if (nodes.empty())
		return;
	const int extras = 1 + (int)((k.fruiting() ? k.h.fruits : k.h.blooms) * 5);
	for (int i = 0; i < extras; i++) {
		const auto [x, y] = nodes[(size_t)k.rng.below((int)nodes.size())];
		if (k.fruiting() && k.h.fruit != Fruit::None)
			parts::fruit(k.c, k.h, x, y, 1 + k.h.fruitSize * 3, k.ripe(), k.rng);
		else if ((k.flowering() || k.budding()) && k.h.bloom != Bloom::None)
			parts::bloom(k.c, k.h, x, y, 1 + k.h.bloomSize * 2, k.flowering());
	}
}

void trailer(Sketch &k)
{
	const int runners = 2 + (int)(k.h.leaves * 3);
	std::vector<std::pair<float, float>> nodes;
	for (int i = 0; i < runners; i++) {
		const float side = i & 1 ? 1.f : -1.f, end = k.cx + side * k.half * k.rng.range(0.5f, 1.f);
		k.c.curve(k.cx, 1, (k.cx + end) / 2, k.rng.range(1, 3), end, k.rng.range(0, 2), 1, 1, Part::Stem, k.h.stem);
		for (float t = 0.2f; t <= 1; t += 0.3f)
			nodes.push_back({ k.cx + (end - k.cx) * t, 1 });
	}
	for (const auto &[x, y] : nodes)
		leafOf(k, x, y, k.rng.range(-0.6f, 0.6f), std::min(k.top, 3 + k.h.leafSize * k.half * 0.5f), greenOf(k));
	if ((k.flowering() || k.budding()) && k.h.bloom != Bloom::None)
		for (int i = 0; i < 1 + (int)(k.h.blooms * 3); i++) {
			const auto [x, y] = nodes[(size_t)k.rng.below((int)nodes.size())];
			const float up = k.top * k.rng.range(0.4f, 0.8f);
			k.c.hair({ .x0 = x, .y0 = 1, .cx = x + k.rng.range(-1.5f, 1.5f), .cy = up * 0.5f, .x1 = x, .y1 = up, .foot = colour::scale(k.h.stem, 0.7f), .tip = k.h.stem });
			parts::bloom(k.c, k.h, x, up, 1 + k.h.bloomSize * 2, k.flowering());
		}
	if (!k.fruiting() || k.h.fruit == Fruit::None)
		return;
	const int n = k.h.fruit == Fruit::Gourd ? 1 + (int)(k.h.fruits * 1.5f) : 2 + (int)(k.h.fruits * 4);
	for (int i = 0; i < n; i++)
		parts::fruit(k.c, k.h, k.cx + k.rng.range(-k.half, k.half) * 0.6f, k.h.fruit == Fruit::Gourd ? 0 : 3,
				k.h.fruit == Fruit::Gourd ? 1.5f + k.h.fruitSize * k.half * 0.35f : 1 + k.h.fruitSize * 2, k.ripe(), k.rng);
}

void mushroom(Sketch &k)
{
	const int n = 1 + (int)(k.h.fruits * 3);
	for (int i = 0; i < n; i++) {
		const float x = k.cx + (i ? k.rng.range(-k.half, k.half) * 0.7f : 0), small = i ? k.rng.range(0.55f, 0.85f) : 1;
		const float wide = std::min(k.half * 0.9f, 1.5f + k.h.leafSize * k.half * 0.7f) * small * std::max(0.5f, k.s.grow);
		parts::mushroom(k.c, k.h, x, std::max(1.f, k.top * small - wide * 0.6f), wide, k.rng);
	}
}

void moss(Sketch &k)
{
	const float tall = std::min(k.top, 3 + k.h.leaves * 6) * std::max(0.4f, k.s.grow);
	for (int x = (int)(k.cx - k.half); x <= (int)(k.cx + k.half); x++) {
		const float d = (x + 0.5f - k.cx) / std::max(1.f, k.half);
		if (std::abs(d) > 1)
			continue;
		const float h = tall * std::sqrt(1 - d * d) * k.rng.range(0.7f, 1.1f);
		for (int y = 0; y <= (int)h; y++)
			k.c.plot(x, y, Part::Leaf, colour::scale(colour::mix(k.h.green, k.h.dry, k.rng.range(0, 0.25f)), k.rng.range(0.85f, 1.15f)));
	}
	if (k.flowering()) // spore stalks
		for (int i = 0; i < 2 + (int)(k.h.blooms * 6); i++) {
			const float x = k.cx + k.rng.range(-k.half, k.half) * 0.7f, h = tall + k.rng.range(2, 5);
			k.c.line(x, tall * 0.5f, x, h, 1, 1, Part::Stem, k.h.stem);
			k.c.plot((int)x, (int)h, Part::Eye, k.h.eye);
		}
}

void lichen(Sketch &k)
{
	const int n = 3 + (int)(k.h.leaves * 6);
	for (int i = 0; i < n; i++) {
		const float x = k.cx + k.rng.range(-k.half, k.half) * 0.8f, rx = k.rng.range(1.5f, 3.f) * (0.6f + k.h.leafSize), ry = k.rng.range(1, 2.5f);
		k.c.ellipse(x, ry * 0.6f, rx, ry, Part::Leaf, colour::scale(colour::mix(k.h.green, k.h.dry, k.rng.range(0, 0.3f)), k.rng.range(0.9f, 1.15f)));
		if (k.flowering() && k.rng.unit() < k.h.blooms)
			k.c.disc(x, ry * 1.4f, 1, Part::Eye, k.h.eye);
	}
}

void pad(Sketch &k)
{
	for (int i = 0; i < 1 + (int)(k.h.leaves * 2); i++)
		k.c.ellipse(k.cx + k.rng.range(-k.half, k.half) * 0.4f, 0.5f, k.half * k.rng.range(0.5f, 0.95f), 1.3f, Part::Leaf, greenOf(k));
	if (k.h.bloom != Bloom::None && (k.flowering() || k.budding()))
		parts::bloom(k.c, k.h, k.cx, 2, 1 + k.h.bloomSize * 3, k.flowering());
}

void sapling(Sketch &k)
{
	k.c.line(k.cx, 0, k.cx, k.top, k.top > 24 ? 2 : 1, 1, Part::Wood, k.h.stem);
	if (k.h.leaf == Leaf::Needle) { // a conifer's tiers
		for (float y = k.top; y > k.top * 0.25f; y -= 3) {
			const float w = (1 - y / std::max(1.f, k.top)) * k.half * 0.9f + 1;
			for (const float side : { -1.f, 1.f })
				k.c.line(k.cx, y, k.cx + side * w, y - w * 0.35f, 1, 1, Part::Leaf, greenOf(k));
		}
		return;
	}
	for (int i = 0; i < 2 + (int)(k.h.leaves * 3); i++) {
		const float y = k.top * k.rng.range(0.45f, 0.85f), side = i & 1 ? 1.f : -1.f, l = k.half * k.rng.range(0.3f, 0.6f);
		k.c.line(k.cx, y, k.cx + side * l, y + l * 0.6f, 1, 1, Part::Wood, k.h.stem);
		for (int j = 0; j < 3; j++)
			k.c.leaf(k.h.leaf, k.cx + side * l, y + l * 0.6f, side * k.rng.range(0.2f, 1.4f), 2 + k.h.leafSize * 4, 0.6f, greenOf(k));
	}
	for (int j = 0; j < 4; j++)
		k.c.leaf(k.h.leaf, k.cx, k.top, k.rng.range(-1.2f, 1.2f), 2 + k.h.leafSize * 4, 0.6f, greenOf(k));
}

void cactus(Sketch &k)
{
	const float w = std::max(1.5f, (1.5f + k.h.leafSize * k.half * 0.6f) * std::max(0.5f, k.s.grow));
	const auto column = [&](float x, float y0, float y1, float ww) {
		k.c.line(x, y0, x, y1 - ww * 0.5f, ww * 2, ww * 2, Part::Leaf, k.h.green);
		for (float rib = x - ww + 1.5f; rib < x + ww - 1; rib += 2)
			k.c.line(rib, y0, rib, y1 - ww, 1, 1, Part::Leaf, colour::scale(k.h.green, 0.8f));
		for (float y = y0 + 1; y < y1; y += 2.5f)
			k.c.plot((int)std::floor(x + (((int)y & 1) ? ww : -ww - 1)), (int)y, Part::Eye, SPINE);
	};
	column(k.cx, 0, k.top, w);
	if (k.h.spread > 0.5f && k.top > 20 && k.s.grow > 0.8f)
		for (const float side : { -1.f, 1.f }) {
			const float y = k.top * k.rng.range(0.3f, 0.55f), x = k.cx + side * (w + 3);
			k.c.line(k.cx, y, x, y, w * 1.2f, w * 1.2f, Part::Leaf, k.h.green);
			column(x, y, y + k.top * 0.35f, w * 0.7f);
		}
	if (k.h.bloom != Bloom::None && (k.flowering() || k.budding()))
		parts::bloom(k.c, k.h, k.cx, k.top - 1, 1 + k.h.bloomSize * 2, k.flowering());
}

} // namespace herbgen::detail
