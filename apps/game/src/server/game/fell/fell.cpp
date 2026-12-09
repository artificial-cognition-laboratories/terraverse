// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/game/fell/fell.h"

#include "src/server/game/forms/forms.h"
#include <stdexcept>

namespace fell {

std::unique_ptr<Fell> Fell::boot(const Json::Value &table, const cut::Cuts &cuts, const forms::Forms &forms)
{
	std::map<std::string, Chops::Tool> tools = Chops::read(table);
	for (const auto &[name, tool] : tools)
		if (!forms.has(name))
			throw std::invalid_argument("tools: no form \"" + name + "\" (forms.json)");
	return std::unique_ptr<Fell>(new Fell(std::move(tools), cuts, forms));
}

Fell::Fell(std::map<std::string, Chops::Tool> tools, const cut::Cuts &cuts, const forms::Forms &forms) :
	trees(),
	chops(Chops::Opts{ /*trees*/ trees, /*forms*/ forms, /*tools*/ std::move(tools) }),
	felled(Felled::Opts{ /*cuts*/ cuts })
{}

void Fell::chop(Server *server, PlayerSAO *who, const Json::Value &payload)
{
	if (const std::optional<Snap> snap = chops.take(server, who, payload))
		felled.fall(server, *snap);
}

} // namespace fell
