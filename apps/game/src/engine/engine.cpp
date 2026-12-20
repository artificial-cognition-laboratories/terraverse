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
#include "src/engine/runtime/state/world/servermap.h"

namespace engine {

World::World(Opts o) :
	folder(std::move(o.folder)),
	share(std::move(o.share)),
	spawn(o.spawn),
	alone(o.alone),
	failed(std::move(o.failed)),
	items(createItemDefManager()),
	nodes(createNodeDefManager()),
	crafts(createCraftDefManager()),
	defs({ .world = *this }),
	terra(std::make_unique<ServerTerra>())
{}
World::~World()
{
	// its map's makers stop before anything they write into goes (its parts go in the reverse of their order)
	if (emerge)
		emerge->stopThreads();
}

IItemDefManager *Definitions::getItemDefManager() { return o.world.items.get(); }
const NodeDefManager *Definitions::getNodeDefManager() { return o.world.nodes.get(); }
ICraftDefManager *Definitions::getCraftDefManager() { return o.world.crafts.get(); }
u16 Definitions::allocateUnknownNodeId(const std::string &name) { return o.world.nodes->allocateDummy(name); }

void World::Shore::add(std::vector<v3s16> &&blocks)
{
	if (blocks.empty())
		return;
	std::lock_guard<std::mutex> lock(m_lock);
	m_blocks.insert(m_blocks.end(), blocks.begin(), blocks.end());
}

std::vector<v3s16> World::Shore::take()
{
	std::lock_guard<std::mutex> lock(m_lock);
	return std::exchange(m_blocks, {});
}

} // namespace engine
