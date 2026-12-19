// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/engine.h"

#include "library/universe/space/orbit/orbit.h"
#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "src/engine/runtime/sim/pile/piles.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/state/terra.h"

namespace engine {

World::World() : terra(std::make_unique<ServerTerra>()) {}
World::~World() = default;

} // namespace engine
