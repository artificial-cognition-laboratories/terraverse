// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/forms/armoury.h"

#include "src/engine/build/define/defs.h"
#include <stdexcept>

namespace forms {

std::unique_ptr<Armoury> Armoury::boot(const Json::Value &table, gear::Materials materials)
{
	std::map<std::string, gear::Construction> out;
	const Json::Value &constructions = defs::need(table, "constructions", "armour.json");
	for (const std::string &name : constructions.getMemberNames())
		out[name] = materials.construction(name, constructions[name]);
	return std::unique_ptr<Armoury>(new Armoury(std::move(materials), std::move(out)));
}

gear::Armour Armoury::made(const std::string &construction, const std::string &material, int slot) const
{
	const auto it = m_constructions.find(construction);
	if (it == m_constructions.end())
		throw std::invalid_argument("armour isn't made as \"" + construction + "\" (armour.json)");
	const gear::Material *of = m_materials.find(material);
	if (!of)
		throw std::invalid_argument("no material \"" + material + "\" (gear.json)");
	if (!gear::takes(it->second, *of))
		throw std::invalid_argument(construction + " can't be made of " + material);
	if (slot < 1 || slot > (int)gear::Slot::Count)
		throw std::invalid_argument("armour's worn somewhere: say which slot");
	return m_materials.piece(it->second, *of, (gear::Slot)(slot - 1));
}

} // namespace forms
