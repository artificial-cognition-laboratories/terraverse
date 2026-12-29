// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/herbgen/herbgen.h"
#include "library/universe/worlds/gen/flora/herbgen/errors.gen.h"
#include "library/platform/error/error.h"
#include <set>

// The herbs into the crop table: each stage's sprite a plantlike block only lent its tile, each plant its stages,
// what sows it and what it gives, each new item its picture
namespace herbgen {

namespace {

const double DAYS = 0.1; // TEMP(2026-12-15): a stage lasts a tenth of a game day while crops are played with

// (`splay`: how far it leans out as it stands, degrees, kept as a group for what draws it: Stand)
Json::Value spriteNode(const std::string &name, const std::string &file, int splay);
// What breaking it gives: its game's own, or made from what sows it and what it yields
Json::Value dropsOf(const Herb &h);
// How many individuals a stage has, its own first: a grass's most, as a field is made of nothing else; what grows wild
// a few once it's grown, as that's how the world's made; one while it's young or a crop's
int individuals(const Herb &h, bool grown);
// A word's first letter upper case
std::string sentence(std::string s);

} // namespace

Baked bake(const std::vector<Herb> &herbs, const Json::Value &crops)
{
	if (herbs.size() > 255)
		err::fail(errors::BadTable, { .detail = std::to_string(herbs.size()) + " herbs: a spot names at most 255" });
	Baked out;
	out.crops = crops;
	Json::Value plants = Json::arrayValue, nodes = Json::objectValue;
	for (const std::string &key : crops["nodes"].getMemberNames()) // (what isn't a herb's sprite stays: the tilled soil's)
		if (key.rfind("core:herb_", 0) != 0 && key.rfind("core:spot_", 0) != 0)
			nodes[key] = crops["nodes"][key];
	// the table's own items, without the herbs' (made again below, so a herb gone or renamed takes its items with it)
	Json::Value items(Json::objectValue);
	if (crops["items"].isObject())
		for (const std::string &name : crops["items"].getMemberNames())
			if (crops["items"][name].get("inventory_image", "").asString().rfind("herb_", 0) != 0)
				items[name] = crops["items"][name];
	std::set<std::string> ids;
	for (const Herb &h : herbs) {
		if (!ids.insert(h.id).second)
			err::fail(errors::BadTable, { .detail = "two herbs are called " + h.id });
		Json::Value plant;
		plant["id"] = h.id;
		plant["name"] = h.name;
		plant["width"] = h.width / 4.0;
		const std::vector<Stage> st = stages(h);
		const Stand stand = standOf(h);
		const double days = h.game.get("days", DAYS).asDouble();
		for (size_t i = 0; i < st.size(); i++) {
			const std::string name = "core:herb_" + h.id + "_" + std::to_string(i), file = "herb_" + h.id + "_" + std::to_string(i) + ".png";
			out.images.push_back({ file, paint(h, st[i]) });
			nodes[name] = spriteNode(h.name, file, stand.splay);
			Json::Value stage;
			stage["node"] = name;
			stage["height"] = st[i].height * 4;
			stage["days"] = i + 1 < st.size() ? days : 0;
			if (stand.across != h.width)
				stage["across"] = stand.across / 4.0; // (blocks, past its cell: else its cell's corner to corner)
			// its other individuals, so neighbours never repeat (each picked by where it is)
			for (int v = 1; v < individuals(h, i + 1 == st.size()); v++) {
				Herb other = h;
				other.variant = h.variant + v * 7;
				const std::string vname = name + "_v" + std::to_string(v), vfile = "herb_" + h.id + "_" + std::to_string(i) + "_v" + std::to_string(v) + ".png";
				out.images.push_back({ vfile, paint(other, st[i]) });
				nodes[vname] = spriteNode(h.name, vfile, stand.splay);
				stage["variants"].append(vname);
			}
			plant["stages"].append(stage);
		}
		if (h.game.isMember("wild"))
			plant["wild"] = h.game["wild"];
		if (h.game.isMember("sward"))
			plant["sward"] = h.game["sward"];
		if (h.game.isMember("seed"))
			plant["seed"] = h.game["seed"];
		plant["drops"] = dropsOf(h);
		plants.append(plant);
		const auto item = [&](const char *field, Icon icon, const std::string &description) {
			const std::string name = h.game.get(field, "").asString();
			if (name.empty())
				return;
			const std::string file = "herb_" + h.id + (icon == Icon::Seed ? "_seed.png" : "_produce.png");
			if (items.isMember(name))
				return;
			out.images.push_back({ file, herbgen::icon(h, icon) });
			items[name]["description"] = description;
			items[name]["groups"] = Json::objectValue;
			items[name]["inventory_image"] = file;
		};
		item("produce", Icon::Produce, h.game.get("produceName", h.name).asString());
		item("seed", Icon::Seed, h.game.get("seedName", sentence(h.name) + " seeds").asString());
	}
	out.crops["plants"] = plants;
	out.crops["nodes"] = nodes;
	out.crops["items"] = items;
	return out;
}

namespace {

int individuals(const Herb &h, bool grown)
{
	return h.habit == Habit::Sward ? 6 : grown && h.game.isMember("wild") ? 3 : 1;
}

Json::Value spriteNode(const std::string &name, const std::string &file, int splay)
{
	Json::Value n;
	n["description"] = name;
	n["drawtype"] = "plantlike";
	n["tiles"].append(file);
	n["paramtype"] = "light";
	n["sunlight_propagates"] = true;
	n["walkable"] = false;
	n["pointable"] = false;
	n["diggable"] = false;
	n["buildable_to"] = true;
	n["drop"] = "";
	n["groups"]["not_in_creative_inventory"] = 1;
	n["groups"]["spot"] = 1;
	if (splay > 0)
		n["groups"]["splay"] = splay;
	return n;
}

Json::Value dropsOf(const Herb &h)
{
	if (h.game.isMember("drops"))
		return h.game["drops"];
	Json::Value out = Json::arrayValue;
	const std::string seed = h.game.get("seed", "").asString(), produce = h.game.get("produce", "").asString();
	const auto add = [&](const std::string &item, double chance, bool ripe) {
		Json::Value d;
		d["item"] = item;
		if (chance < 1)
			d["chance"] = chance;
		if (ripe)
			d["ripe"] = true;
		out.append(d);
	};
	if (!seed.empty() && seed != produce)
		add(seed, 1, false);
	if (!produce.empty())
		add(produce, 1, true);
	if (!seed.empty() && seed != produce)
		add(seed, 0.6, true);
	if (seed.empty() && produce.empty())
		add("core:fibre", 1, false);
	return out;
}

std::string sentence(std::string s)
{
	if (!s.empty())
		s[0] = (char)std::toupper((unsigned char)s[0]);
	return s;
}

} // namespace

} // namespace herbgen
