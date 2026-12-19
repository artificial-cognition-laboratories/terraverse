// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class IItemDefManager;
struct ItemDefinition;

namespace forms {

/*
	What a hand tool is, whatever it's made of (AGENTS.md: an item is form ×
	material): an axe, a saw, a shovel. assets/world/forms.json names them, with
	how each swings. A TypeScript mod's item says its form, and becomes one: a
	tool, of that item group, swinging as the form does. What works the world
	(cuts, digs, felling) asks an item's form, never its name, so a flint axe and
	an iron one both fell trees.
*/
class Forms
{
public:
	// The table (forms.json, read): throws std::invalid_argument naming what's wrong.
	static std::unique_ptr<Forms> boot(const Json::Value &table);

	bool has(const std::string &form) const { return m_forms.count(form) > 0; }
	// An item definition (as defs::item reads one) made a tool of the form: its type, group and how it swings.
	// Throws std::invalid_argument for a form there isn't.
	Json::Value made(const std::string &form, Json::Value def) const;
	// The form an item is, if it's a tool of one.
	std::optional<std::string> of(const ItemDefinition &item) const;
	// Every item that's a tool of the form.
	std::vector<std::string> items(const IItemDefManager &idef, const std::string &form) const;

private:
	explicit Forms(std::map<std::string, Json::Value> forms) : m_forms(std::move(forms)) {}
	std::map<std::string, Json::Value> m_forms; // form → its tool_capabilities
};

} // namespace forms
