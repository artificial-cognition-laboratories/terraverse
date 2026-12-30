// Terraverse: the mods' creature species, an egg of each, and what hatches from one (creatures.h).
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/build/define/defs.h"
#include "src/engine/runtime/game/kinds/kinds_state.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/build/define/items/itemdef.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include <json/json.h>
#include <algorithm>
#include <cstdio>
#include <random>
#include <sstream>

namespace creatures {

namespace {

const std::string EGG = "_egg";

std::string icon(const fauna::Coat &coat);
std::string described(const std::string &name);

// Where a species lives, as its def says ({ biomes, dark, group: [lo, hi] }; none: only from eggs). Throws
// std::runtime_error naming what isn't so.
Lives lives(const Json::Value &v);
} // namespace

std::unique_ptr<Creatures> Creatures::boot(engine::World &world, const std::vector<engine::Content::Creature> &declared, Heard heard)
{
	std::map<std::string, Species> species;
	for (const engine::Content::Creature &c : declared) {
		try {
			Json::Value v;
			Json::CharReaderBuilder r;
			std::string errors;
			std::istringstream in(c.json);
			if (!Json::parseFromStream(r, in, &v, &errors))
				throw std::runtime_error("it isn't JSON: " + errors);
			// (a temper's "shy" unless it says: the first creatures', which said none)
			const std::string temper = v["temper"].isString() ? v["temper"].asString() : "shy";
			const std::optional<Temper> t = temperNamed(temper);
			if (!t)
				throw std::runtime_error("no temper \"" + temper + "\" (calm, shy or hostile)");
			species[c.name] = Species{ specimen::read(v), *t, lives(v["lives"]), drops::read(v["drops"], *world.items),
					drops::fleece(v["fleece"], *world.items) };
		} catch (const std::runtime_error &e) {
			throw BaseException("creatures: " + c.name + ": " + e.what());
		}
		Json::Value def;
		def["description"] = described(c.name) + " egg";
		def["inventory_image"] = icon(species[c.name].body.creature.coat);
		def["groups"]["creative_nature"] = 1;
		if (world.items->isKnown(c.name + EGG))
			throw BaseException("creatures: " + c.name + EGG + " is already a block or item");
		try {
			world.items->registerItem(defs::item(c.name + EGG, def));
		} catch (const std::invalid_argument &e) {
			throw BaseException(std::string("creatures: ") + e.what());
		}
	}
	return std::unique_ptr<Creatures>(new Creatures(world, std::move(species), std::move(heard)));
}

std::optional<std::string> Creatures::hatches(const std::string &item) const
{
	if (item.size() <= EGG.size() || item.compare(item.size() - EGG.size(), EGG.size(), EGG) != 0)
		return std::nullopt;
	const std::string name = item.substr(0, item.size() - EGG.size());
	return m_species.count(name) ? std::optional<std::string>(name) : std::nullopt;
}

const Species *Creatures::species(const std::string &name) const
{
	const auto it = m_species.find(name);
	return it == m_species.end() ? nullptr : &it->second;
}

EntitySAO *Creatures::hatch(ServerEnvironment &env, const Hatching &h)
{
	static std::random_device seeds;
	Json::Value state;
	state["species"] = h.species;
	state["seed"] = h.seed ? *h.seed : seeds();
	if (h.seed)
		state["again"] = true;
	state["heading"] = h.heading;
	if (h.origin == Origin::Wild)
		state["wild"] = true;
	if (h.origin == Origin::Mod)
		state["made"] = true;
	// a mod's, bred: its genes over the species' own (each kept within its plan's range)
	for (const auto &[id, value] : h.genes)
		state["genes"][id] = value;
	// a mod's health for it: its fullest, kept with it (and so it starts full)
	if (h.health) {
		state["hp_max"] = *h.health;
		state["hp"] = *h.health;
	}
	auto obj = std::make_unique<EntitySAO>(&env, h.feet, KIND, kinds::write(state));
	EntitySAO *made = obj.get();
	return env.addActiveObject(std::move(obj)) ? made : nullptr;
}

Specimen Creatures::body(const Specimen &species, uint32_t seed)
{
	Specimen out = species;
	out.creature = specimen::creature(species); // (the lab's individual of it: the species as it was kept)
	out.individual = seed;
	return out;
}

namespace {

// "fauna:red_deer" → "Red deer"
std::string described(const std::string &name)
{
	std::string word = name.substr(name.find(':') + 1);
	for (char &c : word)
		if (c == '_')
			c = ' ';
	if (!word.empty())
		word[0] = char(std::toupper(word[0]));
	return word;
}

// An egg drawn from fills, row by row: its belly's colour (paled), speckled with its back's, lit at the top left.
std::string icon(const fauna::Coat &coat)
{
	const auto hex = [](uint32_t c) {
		char out[8];
		std::snprintf(out, sizeof out, "#%06x", unsigned(c & 0xffffff));
		return std::string(out);
	};
	const auto pale = [](uint32_t c, float by) {
		uint32_t out = 0;
		for (int s = 0; s < 24; s += 8) {
			const float v = float((c >> s) & 0xff);
			out |= uint32_t(v + (255 - v) * by) << s;
		}
		return out;
	};
	const auto fill = [](int x, int y, int w, int h, const std::string &colour) {
		return "^[fill:" + std::to_string(w) + "x" + std::to_string(h) + ":" + std::to_string(x) + "," +
				std::to_string(y) + ":" + colour;
	};
	struct Row { int y, x, w; };
	static const Row ROWS[] = { { 1, 6, 4 }, { 2, 5, 6 }, { 3, 4, 8 }, { 4, 4, 8 }, { 5, 3, 10 }, { 6, 3, 10 },
		{ 7, 3, 10 }, { 8, 3, 10 }, { 9, 3, 10 }, { 10, 3, 10 }, { 11, 3, 10 }, { 12, 4, 8 }, { 13, 5, 6 },
		{ 14, 6, 4 } };
	const std::string shell = hex(pale(coat.belly, 0.35f)), shade = hex(pale(coat.belly, 0.05f));
	std::string out = "[fill:16x16:#00000000";
	for (const Row &r : ROWS) {
		out += fill(r.x, r.y, r.w, 1, shell);
		out += fill(r.x + r.w - 2, r.y, 2, 1, shade); // its right side in shadow
	}
	out += fill(5, 3, 2, 2, hex(pale(coat.belly, 0.8f))); // lit
	const std::string speckle = hex(coat.back);
	for (const auto &[x, y] : { std::pair{ 8, 4 }, { 5, 7 }, { 10, 8 }, { 7, 10 }, { 9, 12 }, { 11, 5 } })
		out += fill(x, y, 1, 1, speckle);
	return out;
}

Lives lives(const Json::Value &v)
{
	Lives l;
	if (v.isNull())
		return l;
	if (!v.isObject())
		throw std::runtime_error("lives is { biomes, dark, group }");
	for (const Json::Value &b : v["biomes"]) {
		const std::string name = b.asString();
		if (std::none_of(std::begin(terragen::BIOME_NAMES), std::end(terragen::BIOME_NAMES), [&](const char *n) { return name == n; }))
			throw std::runtime_error("lives in \"" + name + "\": no such biome");
		l.biomes.insert(name);
	}
	l.dark = v["dark"].asBool();
	if (!v["group"].isNull()) {
		if (!v["group"].isArray() || v["group"].size() != 2)
			throw std::runtime_error("a group is [least, most]");
		l.lo = v["group"][0].asInt();
		l.hi = v["group"][1].asInt();
		if (l.lo < 1 || l.hi < l.lo || l.hi > 12)
			throw std::runtime_error("a group is [least, most], 1..12");
	}
	return l;
}

} // namespace

} // namespace creatures
