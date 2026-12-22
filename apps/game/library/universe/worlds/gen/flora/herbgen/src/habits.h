// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/herbgen/src/canvas.h"

namespace herbgen::detail {

// What a habit's painter is given: the sprite, the herb at its stage, and where it stands in it
struct Sketch
{
	Canvas &c;
	const Herb &h;
	const Stage &s;
	Rng &rng;
	float cx;   // its foot, across
	float top;  // how tall it's grown, pixels
	float half; // how far either side of its foot it may reach, pixels
	bool budding() const { return s.phase == Phase::Bud; }
	bool flowering() const { return s.phase == Phase::Flower; }
	bool fruiting() const { return s.phase == Phase::Fruit || s.phase == Phase::Ripe; }
	bool ripe() const { return s.phase == Phase::Ripe; }
};

// What every painter draws with
// A blade from (x, y) toward `angle`, `len` long, its tip bent down by droop; `wide` pixels at its foot
void blade(Sketch &k, float x, float y, float angle, float len, float wide, uint32_t g);
// A leaf of the herb's kind (a compound one as a frond)
void leafOf(Sketch &k, float x, float y, float angle, float len, uint32_t g, float stalk = 0.2f);
// How long a piece from (x, y) toward `angle` may be and stay in the sprite (a tip leaning out `lean` more across
// for each pixel along), no longer than `len`
float fit(const Sketch &k, float x, float y, float angle, float len, float lean = 0);
// A seedling: what every crop but a grass is first, a stalk and its seed leaves
void seedling(Sketch &k);
// The herb's green, a little varied, browning as it ripens
uint32_t greenOf(Sketch &k, float dry = 0);

// Each habit's painter, by its Habit
using Painter = void (*)(Sketch &k);
Painter painterOf(Habit h);

} // namespace herbgen::detail
