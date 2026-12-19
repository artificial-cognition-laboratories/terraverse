// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/forms/forms.h"

#include "src/engine/build/define/defs.h"
#include "src/engine/build/define/items/itemdef.h"
#include <stdexcept>

namespace forms {

std::unique_ptr<Forms> Forms::boot(const Json::Value &table)
{
	std::map<std::string, Json::Value> out;
	const Json::Value &forms = defs::need(table, "forms", "forms.json");
	for (const std::string &name : forms.getMemberNames()) {
		const Json::Value &f = forms[name];
		for (const std::string &field : f.getMemberNames())
			if (field != "tool_capabilities")
				throw std::invalid_argument(name + ": no field \"" + field + "\"");
		out[name] = defs::need(f, "tool_capabilities", name);
	}
	// (checked as an item would be, so a typo in one fails here, not when a mod first makes one)
	for (const auto &[name, caps] : out) {
		Json::Value def;
		def["type"] = "tool";
		def["tool_capabilities"] = caps;
		defs::item("forms:" + name, def);
	}
	return std::unique_ptr<Forms>(new Forms(std::move(out)));
}

Json::Value Forms::made(const std::string &form, Json::Value def) const
{
	auto it = m_forms.find(form);
	if (it == m_forms.end())
		throw std::invalid_argument("no form \"" + form + "\" (forms.json)");
	def["type"] = "tool";
	def["groups"][form] = 1;
	def["tool_capabilities"] = it->second;
	return def;
}

std::optional<std::string> Forms::of(const ItemDefinition &item) const
{
	for (const auto &[name, caps] : m_forms)
		if (item.groups.count(name))
			return name;
	return std::nullopt;
}

std::vector<std::string> Forms::items(const IItemDefManager &idef, const std::string &form) const
{
	std::vector<ItemDefinition> all;
	idef.getDefinitions(all);
	std::vector<std::string> out;
	for (const ItemDefinition &d : all)
		if (d.groups.count(form))
			out.push_back(d.name);
	return out;
}

} // namespace forms
