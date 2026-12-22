// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/herbgen/src/habits.h"
#include "library/universe/worlds/gen/flora/herbgen/src/parts.h"
#include <algorithm>
#include <cmath>

// The soft-stemmed habits: grasses, reeds, cereals, rosettes, upright herbs and flowers, bushes, ferns. The woody,
// climbing, low and odd ones are in odd.cpp.
namespace herbgen::detail {

void grass(Sketch &k);
void reed(Sketch &k);
void cereal(Sketch &k);
void rosette(Sketch &k);
void upright(Sketch &k);
void bush(Sketch &k);
void fern(Sketch &k);
void vine(Sketch &k);
void trailer(Sketch &k);
void mushroom(Sketch &k);
void moss(Sketch &k);
void lichen(Sketch &k);
void pad(Sketch &k);
void sapling(Sketch &k);
void cactus(Sketch &k);
void sward(Sketch &k);

namespace {

// indexed by Habit
constexpr Painter PAINTERS[] = { grass, reed, cereal, rosette, upright, bush, fern, vine, trailer, mushroom, moss, lichen, pad, sapling, cactus, sward };
static_assert(sizeof PAINTERS / sizeof *PAINTERS == (size_t)Habit::Sward + 1);

} // namespace

Painter painterOf(Habit h)
{
	return PAINTERS[(size_t)h];
}

void grass(Sketch &k)
{
	const int n = std::max(2, (int)((3 + k.h.leaves * 12) * std::sqrt(k.s.grow)));
	const float dry = k.ripe() ? 0.55f : 0;
	for (int i = 0; i < n; i++) {
		const float bx = k.cx + k.rng.range(-k.half, k.half) * 0.55f;
		const float a = k.rng.range(-1, 1) * (0.15f + 0.75f * k.h.spread);
		blade(k, bx, 0, a, k.top * k.rng.range(0.55f, 1.f), 1 + k.h.leafSize * 2.2f, greenOf(k, dry));
	}
	if (k.h.ear == Ear::None || !(k.flowering() || k.ripe()))
		return;
	const float len = 3 + k.h.bloomSize * 8;
	for (int i = 0; i < 1 + (int)(k.h.blooms * 4); i++) {
		const float sx = k.cx + k.rng.range(-k.half, k.half) * 0.4f, st = k.top * k.rng.range(0.85f, 1.f), lean = k.rng.range(-0.25f, 0.25f);
		const float ex = sx + std::sin(lean) * (st - len), ey = std::cos(lean) * (st - len);
		k.c.line(sx, 0, ex, ey, 1, 1, Part::Stem, greenOf(k, dry));
		parts::ear(k.c, k.h, ex, ey, len, lean * 1.5f, k.ripe(), k.rng);
	}
}

void reed(Sketch &k)
{
	const int n = 2 + (int)(k.h.leaves * 3);
	for (int i = 0; i < n; i++) {
		const float sx = k.cx + k.rng.range(-k.half, k.half) * 0.35f, st = k.top * k.rng.range(0.8f, 1.f), lean = k.rng.range(-0.1f, 0.1f);
		const bool head = k.h.ear != Ear::None && k.s.phase != Phase::Sprout && k.s.phase != Phase::Leafy;
		const float len = head ? 4 + k.h.bloomSize * 8 : 0;
		const float ex = sx + std::sin(lean) * (st - len), ey = std::cos(lean) * (st - len);
		k.c.line(sx, 0, ex, ey, 1.6f, 1, Part::Stem, greenOf(k));
		for (int j = 0; j < 2; j++) {
			const float t = k.rng.range(0.1f, 0.5f), side = (i + j) & 1 ? 1.f : -1.f;
			blade(k, sx + (ex - sx) * t, ey * t, side * k.rng.range(0.25f, 0.6f), st * 0.5f, 1 + k.h.leafSize * 2, greenOf(k));
		}
		if (head)
			parts::ear(k.c, k.h, ex, ey, len, lean, true, k.rng);
	}
}

void cereal(Sketch &k)
{
	const int n = std::max(1, (int)((1 + k.h.leaves * 4) * std::min(1.f, k.s.grow * 1.6f)));
	const float dry = k.ripe() ? 0.75f : 0;
	const bool head = k.s.phase == Phase::Flower || k.fruiting();
	const float len = 3 + k.h.bloomSize * 9;
	for (int i = 0; i < n; i++) {
		const float sx = k.cx + k.rng.range(-k.half, k.half) * 0.55f, lean = k.rng.range(-0.08f, 0.08f);
		const float st = k.top * k.rng.range(0.85f, 1.f) - (head ? len : 0);
		const float ex = sx + std::sin(lean) * st, ey = std::cos(lean) * st;
		k.c.line(sx, 0, ex, ey, k.h.leafSize > 0.7f ? 2.2f : 1, 1, Part::Stem, greenOf(k, dry));
		const int leaves = 2 + (int)(st / 22);
		for (int j = 0; j < leaves; j++) {
			const float t = 0.12f + 0.6f * j / leaves, side = (i + j) & 1 ? 1.f : -1.f;
			blade(k, sx + (ex - sx) * t, ey * t, side * k.rng.range(0.5f, 0.9f), std::max(3.f, k.top * 0.4f), 1 + k.h.leafSize * 2.4f, greenOf(k, dry));
		}
		if (k.h.fruit == Fruit::Cob && k.fruiting())
			parts::fruit(k.c, k.h, sx + (ex - sx) * 0.45f + 2, ey * 0.45f, 2 + k.h.fruitSize * 3, k.ripe(), k.rng);
		if (head)
			parts::ear(k.c, k.h, ex, ey, len, lean, k.ripe(), k.rng);
	}
}

void rosette(Sketch &k)
{
	const bool stalks = k.h.bloom != Bloom::None && (k.budding() || k.flowering());
	const float reach = k.top * (k.h.bloom != Bloom::None && k.s.phase != Phase::Leafy && k.s.phase != Phase::Sprout ? 0.5f : 1);
	const int n = std::max(3, (int)((4 + k.h.leaves * 8) * (1.2f - k.h.leafSize * 0.6f) * std::sqrt(k.s.grow)));
	const float fan = 0.6f + 0.9f * k.h.spread, stalk = k.h.leaf == Leaf::Blade ? 0 : 0.15f + 0.4f * std::max(0.f, k.h.leafSize - 0.5f);
	for (int i = 0; i < n; i++) { // the outer first, the inner over them and lighter
		const int j = i % 2 ? i / 2 : n - 1 - i / 2;
		const float a = -fan + 2 * fan * (j + k.rng.range(0.2f, 0.8f)) / n, depth = 1 - std::abs(a) / fan;
		leafOf(k, k.cx + k.rng.range(-1, 1), 1, a, reach * k.rng.range(0.65f, 1.f) / std::max(0.5f, std::cos(a * 0.6f)),
				colour::scale(greenOf(k), 0.85f + 0.2f * depth), stalk);
	}
	if (k.h.fruit == Fruit::Round && (k.fruiting() || k.s.phase == Phase::Grown)) { // a head: a cabbage's, a lettuce's heart
		const float r = std::min(k.half * 0.75f, k.top * 0.45f) * (k.ripe() ? 1 : 0.7f);
		for (int ring = 0; ring < 3; ring++)
			k.c.ellipse(k.cx, r, r * (1 - ring * 0.25f), r * (1 - ring * 0.25f), Part::Fruit, k.h.fruitColour ? colour::scale(k.h.fruitColour, 1 + ring * 0.08f) : greenOf(k));
	}
	if (k.fruiting() || k.s.phase == Phase::Grown)
		parts::root(k.c, k.h, k.cx, 1 + k.h.fruitSize * 3 * (k.ripe() ? 1 : 0.6f));
	if (!stalks)
		return;
	for (int i = 0; i < 1 + (int)(k.h.blooms * 3); i++) {
		const float sx = k.cx + k.rng.range(-k.half, k.half) * 0.3f, lean = k.rng.range(-0.3f, 0.3f), r = 1 + k.h.bloomSize * 3;
		const float st = k.top * k.rng.range(0.8f, 1.f) - r * 1.5f;
		const float ex = sx + std::sin(lean) * st, ey = std::cos(lean) * st;
		k.c.curve(sx, 0, sx, ey * 0.5f, ex, ey, 1, 1, Part::Stem, k.h.stem);
		parts::bloom(k.c, k.h, ex, ey, r, k.flowering());
	}
}

void upright(Sketch &k)
{
	const int n = std::max(1, (int)(1 + k.h.spread * 2.5f));
	const float node = std::max(3.f, 4 + (1 - k.h.leaves) * 6);
	struct Tip { float x, y; };
	std::vector<Tip> tips, nodes;
	const float scale = std::max(16, k.c.width()) * 0.4f;
	for (int i = 0; i < 2 + (int)(k.h.leaves * 4); i++) { // its foot's leaves
		const float a = k.rng.range(0.7f, 1.4f) * (i & 1 ? 1 : -1);
		leafOf(k, k.cx + k.rng.range(-1, 1), 0, a, (3 + k.h.leafSize * scale * 1.6f) * k.rng.range(0.8f, 1.2f), greenOf(k));
	}
	for (int i = 0; i < n; i++) {
		const float sx = k.cx + (n > 1 ? k.rng.range(-k.half, k.half) * 0.4f : 0), lean = k.rng.range(-0.25f, 0.25f) * k.h.spread;
		const float st = k.top * (i == 0 ? 1 : k.rng.range(0.7f, 0.95f)) - (k.h.bloom != Bloom::None ? 2 + k.h.bloomSize * 3 : 0);
		const float ex = sx + std::sin(lean) * st, ey = std::cos(lean) * st;
		k.c.curve(sx, 0, sx + (ex - sx) * 0.2f, ey * 0.5f, ex, ey, k.h.leafSize > 0.75f ? 2 : 1, 1, Part::Stem, k.h.stem);
		tips.push_back({ ex, ey });
		int j = 0;
		for (float y = node * 0.7f; y < st * 0.92f; y += node, j++) {
			const float t = y / st, px = sx + (ex - sx) * t + (sx - ex) * 0.2f * t * (1 - t), side = (j + i) & 1 ? 1.f : -1.f;
			const float len = (2.5f + k.h.leafSize * scale * 1.3f) * (1 - t * 0.45f);
			leafOf(k, px, y, side * (0.9f + k.h.droop * 0.8f), len, greenOf(k));
			nodes.push_back({ px + side * 1.5f, y });
			if (k.h.spread > 0.55f && j % 3 == 1 && t < 0.75f) { // a side shoot, flowering too
				const float bl = st * 0.25f, bx = px + side * bl * 0.6f, by = y + bl * 0.8f;
				k.c.line(px, y, bx, by, 1, 1, Part::Stem, k.h.stem);
				tips.push_back({ bx, by });
			}
		}
	}
	if (k.fruiting() && k.h.fruit != Fruit::None && !nodes.empty())
		for (int i = 0; i < 1 + (int)(k.h.fruits * 5); i++) {
			const size_t low = nodes.size() / 3; // (on its upper two thirds)
			const Tip &at = nodes[low + (size_t)k.rng.below((int)(nodes.size() - low))];
			parts::fruit(k.c, k.h, at.x, at.y - 1, 1 + k.h.fruitSize * 3, k.ripe(), k.rng);
		}
	if (k.fruiting() || k.s.phase == Phase::Grown)
		parts::root(k.c, k.h, k.cx, 1 + k.h.fruitSize * 3);
	if (k.h.bloom == Bloom::None || !(k.budding() || k.flowering()))
		return;
	const float r = 1 + k.h.bloomSize * 3;
	for (const Tip &t : tips) {
		if (k.h.bloom == Bloom::Spike) // florets up the stem's top
			for (float y = t.y * 0.65f; y <= t.y; y += 1.5f)
				for (const float side : { -1.f, 1.f })
					k.c.plot((int)std::floor(t.x + side * (k.budding() ? 0.5f : 0.6f + r * 0.35f)), (int)y, Part::Petal,
							k.budding() ? colour::mix(k.h.green, k.h.petal, 0.4f) : colour::scale(k.h.petal, k.rng.range(0.9f, 1.1f)));
		parts::bloom(k.c, k.h, t.x, t.y, r, k.flowering());
	}
}

void bush(Sketch &k)
{
	const float rx = k.half, ry = k.top * 0.5f, cy = k.top * 0.5f;
	for (int i = 0; i < 3; i++)
		k.c.line(k.cx + k.rng.range(-1, 1), 0, k.cx + k.rng.range(-rx, rx) * 0.5f, cy, 1.5f, 1, Part::Stem, k.h.stem);
	const float len = 2.5f + k.h.leafSize * std::min(16.f, rx * 0.55f);
	const int n = std::clamp((int)(rx * ry / (len * len * 0.3f) * (0.8f + k.h.leaves * 1.6f)), 8, 320);
	for (int i = 0; i < n; i++) { // the back first, darker; the front over it
		float u, v;
		do {
			u = k.rng.range(-1, 1);
			v = k.rng.range(-1, 1);
		} while (u * u + v * v > 1);
		const float x = k.cx + u * (rx - len * 0.4f), y = cy + v * (ry - len * 0.4f), depth = (float)i / n;
		const uint32_t g = colour::scale(greenOf(k), 0.72f + 0.3f * depth + 0.08f * v);
		k.c.leaf(k.h.leaf == Leaf::Compound || k.h.leaf == Leaf::Frond ? Leaf::Oval : k.h.leaf, x, y, k.rng.range(-2.8f, 2.8f),
				len * k.rng.range(0.7f, 1.1f), 0.4f + k.h.leafSize * 0.5f, g);
	}
	const int extras = (int)(rx * ry * 0.05f * (k.fruiting() ? k.h.fruits : k.h.blooms));
	for (int i = 0; i < extras; i++) {
		const float u = k.rng.range(-0.8f, 0.8f), v = k.rng.range(-0.8f, 0.8f);
		if (k.fruiting() && k.h.fruit != Fruit::None)
			parts::fruit(k.c, k.h, k.cx + u * rx, cy + v * ry, 1 + k.h.fruitSize * 2, k.ripe(), k.rng);
		else if ((k.flowering() || k.budding()) && k.h.bloom != Bloom::None)
			parts::bloom(k.c, k.h, k.cx + u * rx, cy + v * ry, 1 + k.h.bloomSize * 2, k.flowering());
	}
}

void fern(Sketch &k)
{
	const int n = std::max(2, (int)((3 + k.h.leaves * 6) * std::sqrt(k.s.grow)));
	const float fan = 0.25f + 0.75f * k.h.spread;
	for (int i = 0; i < n; i++) {
		const float a = -fan + 2 * fan * (i + k.rng.range(0.2f, 0.8f)) / n;
		const float x = k.cx + k.rng.range(-1, 1);
		parts::frond(k.c, k.h, x, 0, a, fit(k, x, 0, a, k.top * k.rng.range(0.75f, 1.05f), 0.15f), k.h.droop * 0.4f * (a < 0 ? -1 : 1), greenOf(k), k.rng);
	}
}

float fit(const Sketch &k, float x, float y, float angle, float len, float lean)
{
	const float across = std::sin(angle) + (angle < 0 ? -lean : lean), up = std::cos(angle);
	float most = len;
	if (across > 0.01f)
		most = std::min(most, (k.c.width() - 1.5f - x) / across);
	if (across < -0.01f)
		most = std::min(most, (x - 0.5f) / -across);
	if (up > 0.01f)
		most = std::min(most, (k.c.height() - 1.5f - y) / up);
	return std::max(1.f, most);
}

void blade(Sketch &k, float x, float y, float angle, float len, float wide, uint32_t g)
{
	const float side = angle < 0 ? -1.f : 1.f;
	len = fit(k, x, y, angle, len, k.h.droop * 0.35f);
	const float tx = x + std::sin(angle) * len + side * k.h.droop * len * 0.35f, ty = y + std::cos(angle) * len * (1 - k.h.droop * 0.3f);
	const float mx = x + std::sin(angle) * len * 0.45f, my = y + std::cos(angle) * len * 0.7f;
	k.c.curve(x, y, mx, my, tx, ty, wide, 1, Part::Leaf, g);
}

void leafOf(Sketch &k, float x, float y, float angle, float len, uint32_t g, float stalk)
{
	len = fit(k, x, y, angle, len, 0.3f);
	if (k.h.leaf == Leaf::Compound || k.h.leaf == Leaf::Frond)
		return parts::frond(k.c, k.h, x, y, angle, len, k.h.droop * 0.3f, g, k.rng);
	if (k.h.leaf == Leaf::Blade)
		return blade(k, x, y, angle, len, 1 + k.h.leafSize * 2, g);
	// a stalk out, then the leaf
	const float px = x + std::sin(angle) * len * stalk, py = y + std::cos(angle) * len * stalk;
	k.c.line(x, y, px, py, len > 20 ? 1.6f : 1, 1, Part::Stem, k.h.stem);
	k.c.leaf(k.h.leaf, px, py, angle + k.h.droop * 0.5f * (angle < 0 ? -1 : 1), len * (1 - stalk), 0.4f + k.h.leafSize * 0.6f, g);
}

uint32_t greenOf(Sketch &k, float dry)
{
	return colour::scale(colour::mix(k.h.green, k.h.dry, dry + k.rng.range(0, 0.12f)), k.rng.range(0.88f, 1.1f));
}

} // namespace herbgen::detail
