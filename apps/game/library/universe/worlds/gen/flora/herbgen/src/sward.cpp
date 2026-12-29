// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/herbgen/src/habits.h"
#include "library/universe/worlds/gen/flora/herbgen/src/parts.h"
#include <algorithm>
#include <cmath>

// Tufts (sprint 193; redrawn 2026-12-28): a few thin blades from a foot narrower than the sprite, curving out and over,
// air between them. A sward's is an open one: its field is many of them, each turned and set its own way by what draws
// it, overlapping, so the ground's covered by their number and never by one sprite. (Till then a sward was a strip of
// upright blades rooted edge to edge: in a field its bottoms closed into slabs, its sprites into sheets.)
namespace herbgen::detail {

namespace {

struct Tuft
{
	int blades;        // its tall ones
	int low;           // short ones round its foot, so it doesn't start from a point
	float foot;        // how far its roots spread, of the sprite's half width
	float fan;         // how far its tips reach, of the sprite's half width
	float shortest;    // its shortest tall blade, of its height
	float dry;         // how ripe it's gone, 0..1
};

void tuft(Sketch &k, const Tuft &t);
// Its seed heads, on stems thin as its blades
void heads(Sketch &k, int n, float len, float foot, float dry);

} // namespace

void sward(Sketch &k)
{
	const float dry = k.ripe() ? 0.32f : 0, young = std::sqrt(k.s.grow);
	tuft(k, { .blades = std::max(3, (int)std::lround((3.2f + k.h.leaves * 4.2f) * young)),
		.low = 1 + (int)std::lround(k.h.leaves * 2), .foot = 0.42f, .fan = 0.45f + 0.6f * k.h.spread, .shortest = 0.45f, .dry = dry });
	if (k.h.ear != Ear::None && (k.flowering() || k.ripe()))
		heads(k, 1 + (int)std::lround(k.h.blooms * 2.4f * k.rng.unit()), 3 + k.h.bloomSize * 6, 0.3f, dry);
}

// One plant of its own: more blades from a tighter foot, arching to every side
void grass(Sketch &k)
{
	const float dry = k.ripe() ? 0.55f : 0;
	tuft(k, { .blades = std::max(4, (int)std::lround((4 + k.h.leaves * 9) * std::sqrt(k.s.grow))), .low = 2 + (int)(k.h.leaves * 3),
		.foot = 0.24f, .fan = 0.5f + 0.5f * k.h.spread, .shortest = 0.6f, .dry = dry });
	if (k.h.ear != Ear::None && (k.flowering() || k.ripe()))
		heads(k, 1 + (int)(k.h.blooms * 4), 3 + k.h.bloomSize * 8, 0.2f, dry);
}

namespace {

void tuft(Sketch &k, const Tuft &t)
{
	const float half = k.c.width() / 2.f, edge = half - 1;
	const auto blade = [&](float side, float len, float reach) {
		// (its foot in the shade of the rest, its tip in the light, a little gone over; now and then one's dead)
		const bool dead = k.rng.unit() < 0.06f + t.dry * 0.35f;
		const uint32_t g = colour::scale(greenOf(k, t.dry * k.rng.range(0.4f, 1.f)), k.rng.range(0.86f, 1.1f));
		const uint32_t own = dead ? colour::mix(g, k.h.dry, k.rng.range(0.45f, 0.8f)) : g;
		const float x = k.cx + side * t.foot * half + k.rng.range(-1, 1);
		const float tip = std::clamp(x + reach, k.cx - edge, k.cx + edge), out = std::abs(tip - x);
		// bowed: up most of its height before it leans, its tip over and down by its droop
		const float up = std::max(2.f, len - out * k.h.droop * 0.7f);
		k.c.hair({ .x0 = x, .y0 = 0, .cx = x + (tip - x) * 0.22f, .cy = std::min(k.c.height() - 1.f, len * (0.62f + 0.35f * k.h.droop)),
			.x1 = tip, .y1 = up, .foot = colour::scale(own, 0.58f), .tip = colour::scale(colour::mix(own, k.h.dry, 0.05f), 1.1f),
			.wide = k.h.leafSize > 0.55f ? 0.4f : 0 });
	};
	for (int i = 0; i < t.low; i++) {
		const float side = k.rng.range(-1.2f, 1.2f), len = k.top * k.rng.range(0.16f, 0.36f);
		blade(side, len, side * len * 0.5f);
	}
	// (each its own share of the fan, jittered in it, drawn in a mixed order so none's always in front)
	for (int i = 0; i < t.blades; i++) {
		const int j = (i * 5 + 2) % t.blades == i ? i : (t.blades % 5 ? (i * 5 + 2) % t.blades : i);
		const float side = std::clamp(((j + k.rng.range(0.1f, 0.9f)) / t.blades) * 2 - 1, -1.f, 1.f);
		const float len = k.top * k.rng.range(t.shortest, 1.f) * (1 - 0.22f * std::abs(side));
		const float reach = (side * 0.75f + k.rng.range(-0.35f, 0.35f)) * t.fan * std::min(half, len * 0.6f);
		blade(side * k.rng.range(0.6f, 1.f), len, reach);
	}
}

void heads(Sketch &k, int n, float len, float foot, float dry)
{
	const float half = k.c.width() / 2.f;
	for (int i = 0; i < n; i++) {
		const float x = k.cx + k.rng.range(-foot, foot) * half, st = k.top * k.rng.range(0.85f, 1.f) - len * 0.9f;
		const float lean = k.rng.range(-0.22f, 0.22f), ex = x + std::sin(lean) * st, ey = std::cos(lean) * st;
		const uint32_t g = greenOf(k, 0.15f + dry);
		k.c.hair({ .x0 = x, .y0 = 0, .cx = x + (ex - x) * 0.25f, .cy = ey * 0.6f, .x1 = ex, .y1 = ey,
			.foot = colour::scale(g, 0.62f), .tip = colour::scale(g, 1.08f) });
		parts::ear(k.c, k.h, ex, ey, len, lean * 1.5f, k.ripe() || k.rng.unit() < 0.4f, k.rng);
	}
}

} // namespace

} // namespace herbgen::detail
