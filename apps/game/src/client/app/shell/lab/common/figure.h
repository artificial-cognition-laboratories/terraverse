// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/scenes/quads.h"
#include <vector>

namespace lab::figure {

// The player, as a lab draws it beside what it shows for scale: legs, body, head. Metres.
constexpr float TALL = 1.8f, HALF = 0.25f;

// A box's six faces, wound so shell::Quads draws them from outside.
void box(std::vector<shell::Quads::Quad> &out, v3f lo, v3f hi, video::SColor colour);
// The figure standing with its feet at `foot`.
void person(std::vector<shell::Quads::Quad> &out, v3f foot);

} // namespace lab::figure
