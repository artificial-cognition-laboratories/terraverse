// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/forms/forms.h"

#include "src/engine/build/define/defs.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/tool.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <stdexcept>

namespace forms {

namespace {
// tool_capabilities as the form has them in steel, for how it's worked in another material.
Json::Value capable(const Json::Value &steel, const gear::Worked &w);
// Harm as health is counted, in whole points: by kind, and no fewer in all than it rounds to.
std::array<int, std::size(HARMS)> whole(const gear::Harm &harm);
// How it's fought with, read: every field optional, one that isn't there or out of its range refused.
Fight fightOf(const std::string &form, const Json::Value &v);
// What the client needs of that and the world reads back, as an item's groups: its weight (g), how it swings
// (1 chopped, 2 thrust, 3 slashed), and that it guards.
constexpr char HEFT[] = "heft", SWINGS[] = "swings", GUARDS[] = "guards";
} // namespace

std::unique_ptr<Forms> Forms::boot(const Json::Value &table, gear::Materials materials)
{
	std::map<std::string, Kind> out;
	const Json::Value &forms = defs::need(table, "forms", "forms.json");
	const std::set<std::string> fields = { "head", "haft", "harm", "takes", "sweep", "fights", "tool_capabilities" };
	for (const std::string &name : forms.getMemberNames()) {
		const Json::Value &f = forms[name];
		for (const std::string &field : f.getMemberNames())
			if (!fields.count(field))
				throw std::invalid_argument(name + ": no field \"" + field + "\"");
		out[name] = { .form = materials.form(name, f), .capabilities = defs::need(f, "tool_capabilities", name),
			.sweep = f["sweep"].asInt(),
			.fights = f.isMember("fights") ? std::optional(fightOf(name, f["fights"])) : std::nullopt };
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
	const gear::Worked worked = m_materials.work(it->second.form, *of);
	def["tool_capabilities"] = capable(it->second.capabilities, worked);
	def["groups"][HEFT] = std::clamp((int)std::lround(worked.mass * 1000), 1, 32000);
	if (const std::optional<Fight> &f = it->second.fights) {
		def["range"] = f->reach;
		def["groups"][SWINGS] = 1 + (int)f->swing;
		if (f->guard > 0)
			def["groups"][GUARDS] = 1;
	}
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

Fight Forms::fight(const ItemDefinition &item) const
{
	const std::optional<std::string> form = of(item);
	if (!form)
		return {};
	Fight f = m_forms.at(*form).fights.value_or(Fight{});
	constexpr float HAFTED = 100; // cm³ of haft
	f.hafted = m_forms.at(*form).form.haft >= HAFTED;
	f.kg = itemgroup_get(item.groups, HEFT) / 1000.f;
	if (item.tool_capabilities) {
		float all = 0, blunt = 0;
		for (const auto &[kind, harm] : item.tool_capabilities->damageGroups) {
			all += harm;
			blunt += kind == "blunt" ? harm : 0;
		}
		f.blunt = all > 0 ? blunt / all : 0;
	}
	return f;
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

Fight fightOf(const std::string &form, const Json::Value &v)
{
	Fight f;
	const auto bad = [&](const std::string &what) { throw std::invalid_argument(form + ": fights " + what); };
	struct Field { const char *name; float Fight::*to; float lo, hi; };
	static constexpr Field FIELDS[] = {
		{ "reach", &Fight::reach, 1, 8 }, { "arc", &Fight::arc, 0, 90 }, { "crit", &Fight::crit, 0, 1 }, { "guard", &Fight::guard, 0, 0.9f },
	};
	if (!v.isObject())
		bad("is { reach, arc, crit, guard, swing }");
	for (const std::string &name : v.getMemberNames()) {
		if (name == "swing") {
			static constexpr const char *SWUNG[] = { "chop", "thrust", "slash" }; // (Swing's order)
			const auto as = std::find(std::begin(SWUNG), std::end(SWUNG), v[name].asString());
			if (as == std::end(SWUNG))
				bad("swing: chop, thrust or slash");
			f.swing = (Fight::Swing)(as - std::begin(SWUNG));
			continue;
		}
		const Field *field = std::find_if(std::begin(FIELDS), std::end(FIELDS), [&](const Field &k) { return name == k.name; });
		if (field == std::end(FIELDS))
			bad("has no field \"" + name + "\"");
		if (!v[name].isNumeric() || v[name].asFloat() < field->lo || v[name].asFloat() > field->hi)
			bad(name + " is from " + std::to_string(field->lo) + " to " + std::to_string(field->hi));
		f.*(field->to) = v[name].asFloat();
	}
	return f;
}

std::array<int, std::size(HARMS)> whole(const gear::Harm &harm)
{
	std::array<int, std::size(HARMS)> out{};
	const float all = harm.total();
	int left = std::max(1, (int)std::lround(all));
	const float scale = all > 0 ? left / all : 0;
	std::array<float, std::size(HARMS)> over{};
	for (size_t i = 0; i < out.size(); i++) {
		const float share = harm.*(HARMS[i].second) * scale;
		out[i] = (int)share;
		over[i] = share - out[i];
		left -= out[i];
	}
	for (; left > 0; left--) {
		const size_t most = std::max_element(over.begin(), over.end()) - over.begin();
		out[most]++;
		over[most] = 0;
	}
	return out;
}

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
	const std::array<int, std::size(HARMS)> harm = whole(w.harm);
	for (size_t i = 0; i < harm.size(); i++)
		if (harm[i] > 0)
			out["damage_groups"][HARMS[i].first] = harm[i];
	return out;
}

} // namespace

} // namespace forms
