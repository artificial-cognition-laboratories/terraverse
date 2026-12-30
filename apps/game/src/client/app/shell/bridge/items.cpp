// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/bridge/items.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/tool.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/game/cut/blocks.h"
#include <cmath>
#include <set>

namespace shell {

namespace {

// A baked picture's address for the page (views::itemDir(), served as shell://item/)
Json::Value served(const Json::Value &file);
// Which of the catalogue's tabs a thing is listed in.
const char *categoryOf(const ItemDefinition &def);

} // namespace

bool Items::ready() const
{
	return m_opts.client->itemdefReceived() && m_opts.client->mediaReceived() &&
			m_opts.client->itemPictures().received();
}

const Json::Value &Items::describe(const std::string &name)
{
	auto found = m_described.find(name);
	if (found != m_described.end())
		return found->second;

	const ItemDefinition &def = m_opts.client->idef()->get(name);
	Json::Value info;
	info["description"] = def.description.empty() ? name : def.description;
	// grams, as the item declares (an item is form × material, its mass real): what the page shows weight by
	const auto grams = def.groups.find("mass_g");
	info["mass"] = grams == def.groups.end() ? Json::Value() : Json::Value(grams->second / 1000.0);

	// what wears: how many blows it lasts, and the hardest rock it bites as it should, if it breaks rock (sprint 204)
	info["tool"] = Json::nullValue;
	if (def.tool_capabilities && def.tool_capabilities->punch_attack_uses > 0) {
		const ToolCapabilities &tool = *def.tool_capabilities;
		const auto cracks = tool.groupcaps.find("cracky");
		info["tool"]["uses"] = tool.punch_attack_uses;
		info["tool"]["bites"] = cracks == tool.groupcaps.end() ? Json::Value() : Json::Value(cracks->second.maxlevel);
	}

	// worn: which slot of the worn list it goes in (a shift-click puts it there)
	const int slot = itemgroup_get(def.groups, "wear");
	info["slot"] = slot ? Json::Value(slot - 1) : Json::Value();

	// armour: what it weighs, the share of each kind of harm it stops where it covers, and how many blows it stands (sprint 205)
	info["armour"] = Json::nullValue;
	if (def.armour) {
		info["armour"]["mass"] = def.armour->mass;
		for (const auto &[kind, stops] : HARMS)
			info["armour"]["stops"][kind] = def.armour->stops.*stops;
		info["armour"]["uses"] = std::round(def.armour->uses);
	}

	// drawn when the server was prepared (client/render/bake): an item it hasn't any for has nothing to draw
	const Json::Value &pictures = m_opts.client->itemPictures().of(name);
	info["icon"] = served(pictures["icon"]);
	if (pictures["faces"].isObject()) {
		info["faces"]["top"] = served(pictures["faces"]["top"]);
		info["faces"]["bottom"] = served(pictures["faces"]["bottom"]);
		info["faces"]["side"] = served(pictures["faces"]["side"]);
	} else {
		info["faces"] = Json::nullValue;
	}
	return m_described.emplace(name, info).first->second;
}

const std::vector<std::string> &Items::listed()
{
	if (m_listed)
		return *m_listed;
	std::set<std::string> names;
	m_opts.client->idef()->getAll(names);
	std::vector<std::string> out;
	for (const std::string &name : names) {
		const ItemDefinition &def = m_opts.client->idef()->get(name);
		if (name.empty() || def.name != name || def.type == ITEM_NONE || def.description.empty() ||
				name.ends_with("_flowing") ||
				def.groups.count("not_in_creative_inventory"))
			continue;
		out.push_back(name);
	}
	return *(m_listed = std::move(out));
}

Json::Value Items::catalog()
{
	Json::Value result(Json::arrayValue);
	for (const std::string &name : listed()) {
		const ItemDefinition &def = m_opts.client->idef()->get(name);
		Json::Value item = describe(name);
		item["item"] = name;
		item["stackMax"] = def.stack_max;
		// whether it's taken in a form, a stair of it, a slab (sprint 197): a block placed at sixteenths
		item["formable"] = def.type == ITEM_NODE && cut::blocks::placed(m_opts.client->ndef()->get(name));
		item["category"] = categoryOf(def);
		result.append(item);
	}
	return result;
}

namespace {

// The catalogue's tab for each group, the first a thing has winning: a mod's machine placed whole (sprint 142), a block
// of a material (sprint 192) or a substance, a block a mod drew from a shape (sprint 201: furniture), what grows.
constexpr std::pair<const char *, const char *> CATEGORIES[] = {
	{ "wear", "armour" }, { "creative_vehicles", "vehicles" }, { "creative_materials", "materials" }, { "creative_matter", "matter" },
	{ "creative_furniture", "furniture" }, { "creative_nature", "nature" }, { "tree", "nature" }, { "leaves", "nature" },
	{ "plant", "nature" }, { "crumbly", "nature" }, { "liquid", "nature" }, { "creative_functional", "functional" },
};

const char *categoryOf(const ItemDefinition &def)
{
	for (const auto &[group, category] : CATEGORIES)
		if (def.groups.count(group))
			return category;
	return def.type == ITEM_NODE ? "building" : def.type == ITEM_TOOL ? "tools" : "items";
}

Json::Value served(const Json::Value &file)
{
	return file.isString() ? Json::Value("shell://item/" + file.asString()) : Json::Value();
}

} // namespace

} // namespace shell
