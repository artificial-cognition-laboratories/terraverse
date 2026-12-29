// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/mods/sidecar/content_recipes.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"

namespace sidecar::content {

void recipesOf(const mp::Value &p, Content &content)
{
	for (const mp::Value &r : p.at("recipes").asArray()) {
		Content::Recipe recipe{ .output = r.at("output").asString(), .width = (u32)r.at("width").asInt(), .items = {},
			.shapeless = r.at("shapeless").asBool(), .tools = {} };
		for (const mp::Value &tool : r.at("tools").asArray())
			recipe.tools.push_back(tool.asString());
		for (const mp::Value &item : r.at("items").asArray())
			recipe.items.push_back(item.asString());
		content.recipes.push_back(std::move(recipe));
	}
	for (const mp::Value &f : p.at("firings").asArray())
		content.firings.push_back({ .oven = f.at("at").asString(), .from = f.at("from").asString(),
			.output = f.at("output").asString(), .seconds = (float)f.at("seconds").asNumber() });
	for (const mp::Value &f : p.at("fuels").asArray())
		content.fuels.push_back({ .from = f.at("from").asString(), .seconds = (float)f.at("seconds").asNumber() });
}

std::string recipesPrinted(const Content &content)
{
	std::string out;
	for (const auto &r : content.recipes) {
		out += r.output + ' ' + std::to_string(r.width) + (r.shapeless ? " any" : "") + ':';
		for (const auto &item : r.items)
			out += item + ',';
		for (const auto &tool : r.tools)
			out += "with " + tool + ',';
		out += '\n';
	}
	for (const auto &f : content.firings)
		out += "fire " + f.oven + ' ' + f.from + ' ' + f.output + ' ' + std::to_string(f.seconds) + '\n';
	for (const auto &f : content.fuels)
		out += "fuel " + f.from + ' ' + std::to_string(f.seconds) + '\n';
	return out;
}

} // namespace sidecar::content
