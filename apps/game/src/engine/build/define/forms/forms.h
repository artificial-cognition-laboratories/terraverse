// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/matter/gear/gear.h"
#include <json/json.h>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class IItemDefManager;
struct ItemDefinition;

namespace forms {

// What a tool's of, if it doesn't say.
inline constexpr char STEEL[] = "steel";

/*
	What a hand tool is, whatever it's made of (AGENTS.md: an item is form ×
	material): an axe, a saw, a shovel. assets/world/forms.json names them, with
	how each swings. A TypeScript mod's item says its form, and becomes one: a
	tool, of that item group, swinging as the form does. What works the world
	(cuts, digs, felling) asks an item's form, never its name, so a flint axe and
	an iron one both fell trees. How well each does is worked out from its material
	(sprint 203: library/universe/matter/gear), against the form in steel, which the
	table describes.
*/
class Forms
{
public:
	// The table (forms.json, read), and what tools are made of: throws std::invalid_argument, or gear's error,
	// naming what's wrong.
	static std::unique_ptr<Forms> boot(const Json::Value &table, gear::Materials materials);

	bool has(const std::string &form) const { return m_forms.count(form) > 0; }
	// An item definition (as defs::item reads one) made a tool of the form, of a material ("bronze"): its type,
	// group, how it swings and works, and its harm. Throws std::invalid_argument for a form or a material there
	// isn't, or one the form can't be made of.
	Json::Value made(const std::string &form, const std::string &material, Json::Value def) const;
	// The form an item is, if it's a tool of one.
	std::optional<std::string> of(const ItemDefinition &item) const;
	// How fast an item of a form works, against the form in steel; 1 for one of none.
	float pace(const ItemDefinition &item) const;
	// Blocks about where it cuts that a tool of the form mows with it; 0: only where it cuts.
	int sweep(const std::string &form) const;
	// Every item that's a tool of the form.
	std::vector<std::string> items(const IItemDefManager &idef, const std::string &form) const;

private:
	struct Kind
	{
		gear::Form form;
		Json::Value capabilities; // tool_capabilities, in steel
		int sweep = 0;
	};
	Forms(gear::Materials materials, std::map<std::string, Kind> forms) :
			m_materials(std::move(materials)), m_forms(std::move(forms)) {}

	gear::Materials m_materials;
	std::map<std::string, Kind> m_forms; // by name
};

} // namespace forms
