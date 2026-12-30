// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/matter/gear/gear.h"
#include <json/json.h>
#include <map>
#include <memory>
#include <string>

namespace forms {

/*
	What armour is, by how it's made (sprint 205): assets/world/armour.json's constructions (mail, plate), as forms.json's
	forms are tools. A mod's item says its construction, what it's of and its slot; what it stops, weighs and stands is
	worked out here (library/universe/matter/gear).
*/
class Armoury
{
public:
	// The table (armour.json, read): throws std::invalid_argument, or gear's error, naming what's wrong.
	static std::unique_ptr<Armoury> boot(const Json::Value &table, gear::Materials materials);

	// A piece for a slot (from 1, as an item's `wear`). Throws std::invalid_argument for a construction, a material or a
	// slot there isn't, or a material the construction doesn't take.
	gear::Armour made(const std::string &construction, const std::string &material, int slot) const;

private:
	Armoury(gear::Materials materials, std::map<std::string, gear::Construction> constructions) :
			m_materials(std::move(materials)), m_constructions(std::move(constructions)) {}

	gear::Materials m_materials;
	std::map<std::string, gear::Construction> m_constructions; // by name
};

} // namespace forms
