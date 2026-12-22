// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/herbgen/src/canvas.h"

// The pieces every habit puts on its stems: drawn at a point, a size in pixels
namespace herbgen::detail::parts {

// A flower open (or a bud, `open` false) at the top of a stem
void bloom(Canvas &c, const Herb &h, float x, float y, float r, bool open);
// An ear of grain or a plume, `len` up from (x, y), leaning `lean`; `ripe` its grain's colour, else green
void ear(Canvas &c, const Herb &h, float x, float y, float len, float lean, bool ripe, Rng &rng);
// A fruit hung or set at (x, y); `ripe` its colour, else green and smaller
void fruit(Canvas &c, const Herb &h, float x, float y, float size, bool ripe, Rng &rng);
// A root's shoulder out of the ground at x
void root(Canvas &c, const Herb &h, float x, float size);
// A mushroom: its stem `tall`, its cap `wide`
void mushroom(Canvas &c, const Herb &h, float x, float tall, float wide, Rng &rng);
// A compound leaf or frond: a midrib from (x, y) toward `angle`, bowed by `bow`, leaflets along it
void frond(Canvas &c, const Herb &h, float x, float y, float angle, float len, float bow, uint32_t green, Rng &rng);

} // namespace herbgen::detail::parts
