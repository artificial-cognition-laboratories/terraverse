// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/fell/fell.h"

#include "src/engine/build/define/forms/forms.h"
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

void Fell::chop(engine::World &world, PlayerSAO *who, const Json::Value &payload)
{
	if (const std::optional<Snap> snap = chops.take(world, who, payload))
		felled.fall(world, *snap);
}

} // namespace fell
