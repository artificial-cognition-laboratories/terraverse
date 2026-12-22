// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/fell/fell.h"

#include "src/engine/build/define/forms/forms.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include <stdexcept>

namespace fell {

std::unique_ptr<Fell> Fell::boot(const Json::Value &table, const forms::Forms &forms,
		breaking::Hits &hits)
{
	std::map<std::string, Chops::Tool> tools = Chops::read(table);
	for (const auto &[name, tool] : tools)
		if (!forms.has(name))
			throw std::invalid_argument("tools: no form \"" + name + "\" (forms.json)");
	return std::unique_ptr<Fell>(new Fell(std::move(tools), forms, hits));
}

Fell::Fell(std::map<std::string, Chops::Tool> tools, const forms::Forms &forms, breaking::Hits &hits) :
	trees(),
	chops(Chops::Opts{ /*trees*/ trees, /*forms*/ forms, /*tools*/ std::move(tools), /*hits*/ hits }),
	felled()
{}

bool Fell::dug(engine::World &world, v3s16 p)
{
	Map &map = world.env->getMap();
	const std::optional<Trees::Tree> tree = trees.at(map, p, *world.terra->forests);
	if (!tree || tree->foot != p)
		return false;
	// all of it from its root up: the break under the root block's floor
	felled.fall(world, Snap{ .tree = *tree, .wood = map.getNode(p).getContent(), .layer = p.Y * shape::STEPS - 1, .way_x = 1, .way_z = 0 });
	return world.env->getMap().getNode(p).getContent() == CONTENT_AIR;
}

void Fell::chop(engine::World &world, PlayerSAO *who, const Json::Value &payload)
{
	if (const std::optional<Snap> snap = chops.take(world, who, payload))
		felled.fall(world, *snap);
}

} // namespace fell
