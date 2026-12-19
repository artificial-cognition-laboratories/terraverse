// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/engine.h"

#include "library/universe/space/orbit/orbit.h"
#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "src/engine/runtime/sim/pile/piles.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/craftdef.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"

namespace engine {

World::World(Opts o) :
	folder(std::move(o.folder)),
	share(std::move(o.share)),
	items(createItemDefManager()),
	nodes(createNodeDefManager()),
	crafts(createCraftDefManager()),
	terra(std::make_unique<ServerTerra>())
{}
World::~World() = default;

} // namespace engine
