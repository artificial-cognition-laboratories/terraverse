// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What the engine draws by that the player chooses (sprint B): read from the client's settings here, and handed
// to the engine's definitions and light curve, which never read settings themselves.
#pragma once

#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/light/light.h"

namespace draw {

TextureSettings textures();
LightSettings light();
// The light curve at the display's gamma, as the player's settings shape it.
void lightCurve();
void lightCurve(float gamma);

} // namespace draw
