// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/mods/recipes.h"
#include "src/engine/build/define/items/craftdef.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/server/server.h"
#include <json/json.h>
#include <set>

namespace mods::recipes {

namespace {
// Two worn tools of a kind in the grid make one with what's left of both, and a twentieth of a life over.
constexpr float MENDED = -0.05f;
// Throws, saying what `what` names that isn't there: a thing, or a tag no thing has.
void known(const IItemDefManager &idef, const std::string &name, const std::string &what);
// The grid's recipe made the engine's craft definition.
void grid(Server *server, const sidecar::Content::Recipe &r);
// Throws if two recipes take the same things in the same pattern (a tag standing for any of its things), so the grid
// would make one of them by chance.
void clashes(const IItemDefManager &idef, const std::vector<sidecar::Content::Recipe> &recipes);
} // namespace

std::unique_ptr<firing::Firing> registered(Server *server, const sidecar::Content &content)
{
	const IItemDefManager &idef = *server->getItemDefManager();
	for (const sidecar::Content::Recipe &r : content.recipes)
		grid(server, r);
	clashes(idef, content.recipes);
	server->getWritableCraftDefManager()->registerCraft(new CraftDefinitionToolRepair(MENDED), server);
	firing::Firing::Opts opts;
	for (const auto &f : content.firings) {
		known(idef, f.from, "a firing of " + f.output + " takes");
		known(idef, f.output.substr(0, f.output.find(' ')), "a firing makes");
		opts.defs.push_back({ .oven = f.oven == "kiln" ? firing::Oven::KILN : firing::Oven::FURNACE, .from = f.from,
			.output = f.output, .seconds = f.seconds });
	}
	for (const auto &f : content.fuels) {
		known(idef, f.from, "a fuel is");
		opts.fuels.push_back({ .from = f.from, .seconds = f.seconds });
	}
	return std::make_unique<firing::Firing>(std::move(opts));
}

std::string cookbook(const sidecar::Content &content)
{
	Json::Value book;
	for (const char *part : { "grid", "fires", "fuels" })
		book[part] = Json::Value(Json::arrayValue);
	for (const sidecar::Content::Recipe &r : content.recipes) {
		Json::Value v;
		v["makes"] = r.output;
		v["width"] = r.shapeless ? 0 : r.width;
		for (const std::string &item : r.items)
			v["takes"].append(item);
		for (const std::string &tool : r.tools)
			v["tools"].append(tool);
		book["grid"].append(v);
	}
	for (const auto &f : content.firings) {
		Json::Value v;
		v["in"] = f.oven;
		v["takes"] = f.from;
		v["makes"] = f.output;
		v["seconds"] = f.seconds;
		book["fires"].append(v);
	}
	for (const auto &f : content.fuels) {
		Json::Value v;
		v["is"] = f.from;
		v["seconds"] = f.seconds;
		book["fuels"].append(v);
	}
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	return Json::writeString(writer, book);
}

namespace {

void grid(Server *server, const sidecar::Content::Recipe &r)
{
	const IItemDefManager &idef = *server->getItemDefManager();
	for (const std::string &name : r.items)
		if (!name.empty())
			known(idef, name, "a recipe for " + r.output + " takes");
	known(idef, r.output.substr(0, r.output.find(' ')), "a recipe makes");
	// (Luanti's manager takes a raw pointer and owns it from here: deleted in its clear())
	CraftDefinition *def = nullptr;
	if (r.shapeless)
		def = new CraftDefinitionShapeless(r.output, r.items, CraftReplacements({}, r.tools));
	else
		def = new CraftDefinitionShaped(r.output, r.width, r.items, {});
	server->getWritableCraftDefManager()->registerCraft(def, server);
}

// A shaped recipe's pattern trimmed to its things, as the grid matches it: its width, and its slots row by row.
std::pair<size_t, std::vector<std::string>> trimmed(const sidecar::Content::Recipe &r)
{
	const size_t w = r.width, h = r.items.size() / w;
	size_t x0 = w, x1 = 0, y0 = h, y1 = 0;
	for (size_t i = 0; i < r.items.size(); i++)
		if (!r.items[i].empty()) {
			x0 = std::min(x0, i % w), x1 = std::max(x1, i % w), y0 = std::min(y0, i / w), y1 = std::max(y1, i / w);
		}
	std::vector<std::string> out;
	for (size_t y = y0; y <= y1; y++)
		for (size_t x = x0; x <= x1; x++)
			out.push_back(r.items[y * w + x]);
	return { x1 - x0 + 1, out };
}

// Whether a slot of one recipe and the same of another could hold the same thing.
bool overlap(const IItemDefManager &idef, const std::string &a, const std::string &b)
{
	if (a == b)
		return true;
	if (a.empty() || b.empty())
		return false;
	const bool ga = a.rfind("group:", 0) == 0, gb = b.rfind("group:", 0) == 0;
	if (ga && gb)
		return false; // (two tags might share a thing; not checked)
	if (ga)
		return itemgroup_get(idef.get(b).groups, a.substr(6)) != 0;
	if (gb)
		return itemgroup_get(idef.get(a).groups, b.substr(6)) != 0;
	return false;
}

void clashes(const IItemDefManager &idef, const std::vector<sidecar::Content::Recipe> &recipes)
{
	std::vector<std::pair<const sidecar::Content::Recipe *, std::pair<size_t, std::vector<std::string>>>> shaped;
	for (const auto &r : recipes)
		if (!r.shapeless)
			shaped.push_back({ &r, trimmed(r) });
	for (size_t i = 0; i < shaped.size(); i++)
		for (size_t j = i + 1; j < shaped.size(); j++) {
			const auto &a = shaped[i].second, &b = shaped[j].second;
			if (a.first != b.first || a.second.size() != b.second.size())
				continue;
			bool same = true;
			for (size_t k = 0; same && k < a.second.size(); k++)
				same = overlap(idef, a.second[k], b.second[k]);
			if (same && shaped[i].first->output != shaped[j].first->output)
				throw BaseException("TypeScript mods: recipes for " + shaped[i].first->output + " and " + shaped[j].first->output +
						" take the same things in the same pattern; the grid can make only one");
		}
}

void known(const IItemDefManager &idef, const std::string &name, const std::string &what)
{
	if (name.rfind("group:", 0) != 0) {
		if (!idef.isKnown(name))
			throw BaseException("TypeScript mods: " + what + " " + name + ", which there isn't");
		return;
	}
	std::set<std::string> all;
	idef.getAll(all);
	const std::string tag = name.substr(6);
	for (const std::string &thing : all)
		if (itemgroup_get(idef.get(thing).groups, tag))
			return;
	throw BaseException("TypeScript mods: " + what + " anything tagged " + tag + ", and nothing is");
}

} // namespace

} // namespace mods::recipes
