// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/herbgen/src/habits.h"
#include "library/universe/worlds/gen/flora/herbgen/src/parts.h"
#include <cmath>

// A sward (sprint 193): a strip of carpet, not one plant. Its blades are rooted edge to edge and stand near upright,
// and what runs off one side comes back on the other, so the cells of a field meet with no seam and it reads as one
// ground cover, as Luanti's grass does. What covers whole places is a sward; what stands among it is a plant.
namespace herbgen::detail {

namespace {

// A blade drawn where it is and again a sprite's width either side: it wraps, so neighbours tile
void wrapped(Sketch &k, float x, float lean, float len, float wide, uint32_t g);

} // namespace

void sward(Sketch &k)
{
	const float w = (float)k.c.width();
	// blades a pixel or two apart all the way across, thinner while it's young
	const int n = std::max(3, (int)(w * (0.35f + k.h.leaves * 0.65f) * std::sqrt(k.s.grow)));
	const float dry = k.ripe() ? 0.45f : 0;
	for (int i = 0; i < n; i++) {
		const float x = (i + k.rng.range(0.f, 1.f)) * w / n;
		const float lean = k.rng.range(-1, 1) * (0.04f + 0.22f * k.h.spread);
		// ragged tops: most short of the full height, a few up to it
		const float len = k.top * (0.4f + 0.6f * std::pow(k.rng.range(0.f, 1.f), 0.7f));
		wrapped(k, x, lean, len, k.h.leafSize > 0.6f ? 2 : 1, greenOf(k, dry * k.rng.range(0.4f, 1.f)));
	}
	if (k.h.ear == Ear::None || !(k.flowering() || k.ripe()))
		return;
	const float len = 3 + k.h.bloomSize * 6;
	for (int i = 0; i < 1 + (int)(k.h.blooms * w / 6); i++) {
		const float sx = k.rng.range(1.f, w - 1), st = k.top * k.rng.range(0.85f, 1.f), lean = k.rng.range(-0.12f, 0.12f);
		const float ex = sx + std::sin(lean) * (st - len), ey = std::cos(lean) * (st - len);
		k.c.line(sx, 0, ex, ey, 1, 1, Part::Stem, greenOf(k, dry));
		parts::ear(k.c, k.h, ex, ey, len, lean, k.ripe(), k.rng);
	}
}

namespace {

void wrapped(Sketch &k, float x, float lean, float len, float wide, uint32_t g)
{
	const float w = (float)k.c.width();
	// (bowed a little at its tip, by its droop)
	const float tx = std::sin(lean) * len * (1 + k.h.droop * 0.6f), ty = std::cos(lean) * len * (1 - k.h.droop * 0.15f);
	const float mx = std::sin(lean) * len * 0.4f, my = std::cos(lean) * len * 0.6f;
	for (const float off : { -w, 0.f, w })
		if (x + off + std::min(0.f, tx) - 2 < w && x + off + std::max(0.f, tx) + 2 >= 0)
			k.c.curve(x + off, 0, x + off + mx, my, x + off + tx, ty, wide, 1, Part::Leaf, g);
}

} // namespace

} // namespace herbgen::detail
