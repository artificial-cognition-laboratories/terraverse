// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/forms/forms.h"

#include "src/engine/build/define/defs.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/tool.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

namespace forms {

namespace {
// tool_capabilities as the form has them in steel, for how it's worked in another material.
Json::Value capable(const Json::Value &steel, const gear::Worked &w);
} // namespace

std::unique_ptr<Forms> Forms::boot(const Json::Value &table, gear::Materials materials)
{
	std::map<std::string, Kind> out;
	const Json::Value &forms = defs::need(table, "forms", "forms.json");
	const std::set<std::string> fields = { "head", "haft", "harm", "takes", "sweep", "tool_capabilities" };
	for (const std::string &name : forms.getMemberNames()) {
		const Json::Value &f = forms[name];
		for (const std::string &field : f.getMemberNames())
			if (!fields.count(field))
				throw std::invalid_argument(name + ": no field \"" + field + "\"");
		out[name] = { .form = materials.form(name, f), .capabilities = defs::need(f, "tool_capabilities", name),
			.sweep = f["sweep"].asInt() };
	}
	std::unique_ptr<Forms> made(new Forms(std::move(materials), std::move(out)));
	// (checked as an item would be, so a typo in one fails here, not when a mod first makes one)
	for (const auto &[name, kind] : made->m_forms)
		defs::item("forms:" + name, made->made(name, STEEL, Json::Value()));
	return made;
}

Json::Value Forms::made(const std::string &form, const std::string &material, Json::Value def) const
{
	const auto it = m_forms.find(form);
	if (it == m_forms.end())
		throw std::invalid_argument("no form \"" + form + "\" (forms.json)");
	const gear::Material *of = m_materials.find(material);
	if (!of)
		throw std::invalid_argument("no material \"" + material + "\" (gear.json)");
	if (!gear::takes(it->second.form, *of))
		throw std::invalid_argument("a " + form + " can't be made of " + material);
	def["type"] = "tool";
	def["groups"][form] = 1;
	def["tool_capabilities"] = capable(it->second.capabilities, m_materials.work(it->second.form, *of));
	return def;
}

std::optional<std::string> Forms::of(const ItemDefinition &item) const
{
	for (const auto &[name, kind] : m_forms)
		if (item.groups.count(name))
			return name;
	return std::nullopt;
}

float Forms::pace(const ItemDefinition &item) const
{
	const std::optional<std::string> form = of(item);
	if (!form || !item.tool_capabilities)
		return 1;
	// (as its times were made: capable())
	const Json::Value &groups = m_forms.at(*form).capabilities["groupcaps"];
	for (const auto &[group, cap] : item.tool_capabilities->groupcaps)
		for (const auto &[rating, seconds] : cap.times)
			if (const Json::Value &steel = groups[group]["times"][std::to_string(rating)]; steel.isNumeric() && seconds > 0)
				return steel.asFloat() / seconds;
	return 1;
}

int Forms::sweep(const std::string &form) const
{
	const auto it = m_forms.find(form);
	return it == m_forms.end() ? 0 : it->second.sweep;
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

namespace {

Json::Value capable(const Json::Value &steel, const gear::Worked &w)
{
	Json::Value out = steel;
	out["full_punch_interval"] = steel["full_punch_interval"].asFloat() * w.swing;
	Json::Value &groups = out["groupcaps"];
	const int uses = std::clamp((int)std::lround(w.uses), 1, (int)U16_MAX);
	for (const std::string &group : groups.getMemberNames()) {
		for (Json::Value &seconds : groups[group]["times"])
			seconds = seconds.asFloat() / w.pace;
		groups[group]["uses"] = uses;
		groups[group]["maxlevel"] = w.grade;
	}
	out["punch_attack_uses"] = uses;
	// TEMP(2026-12-28): the kinds of harm summed into the one a body knows, until a blow carries them (sprint 205)
	out["damage_groups"]["fleshy"] = std::max(1, (int)std::lround(w.harm.total()));
	return out;
}

} // namespace

} // namespace forms
