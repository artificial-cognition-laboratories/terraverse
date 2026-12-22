// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/herbgen/herbgen.h"
#include "library/universe/worlds/gen/flora/herbgen/errors.gen.h"
#include "library/platform/error/error.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <variant>

// The genes as one table: what the lab's panel shows, and what herbs.json's keys read and write
namespace herbgen {

namespace {

using Member = std::variant<float Herb::*, int Herb::*, uint32_t Herb::*, Habit Herb::*, Leaf Herb::*, Bloom Herb::*,
		Ear Herb::*, Fruit Herb::*, Root Herb::*, Cap Herb::*>;
struct Field
{
	Gene gene;
	Member member;
};

const std::vector<const char *> HABITS{ "grass", "reed", "cereal", "rosette", "upright", "bush", "fern", "vine", "trailer",
	"mushroom", "moss", "lichen", "pad", "sapling", "cactus", "sward" };
const std::vector<const char *> LEAVES{ "blade", "oval", "round", "heart", "lobed", "needle", "frond", "compound", "broad" };
const std::vector<const char *> BLOOMS{ "none", "disc", "cup", "spike", "ball", "bell", "star", "puff", "head" };
const std::vector<const char *> EARS{ "none", "ear", "awned", "panicle", "plume", "cattail" };
const std::vector<const char *> FRUITS{ "none", "berry", "pod", "gourd", "long", "cob", "round" };
const std::vector<const char *> ROOTS{ "none", "taper", "globe", "tuber", "bulb" };
const std::vector<const char *> CAPS{ "dome", "flat", "funnel", "ball", "cone" };

using K = Gene::Kind;
const std::vector<Field> FIELDS{
	{ { K::Choice, "habit", "grows like", 0, 0, HABITS }, &Herb::habit },
	{ { K::Whole, "width", "spots across (1, 2, 4)", 1, 4 }, &Herb::width },
	{ { K::Whole, "height", "quarters tall", 1, 12 }, &Herb::height },
	{ { K::Whole, "variant", "individual", 0, 99 }, &Herb::variant },
	{ { K::Choice, "leaf", "leaf", 0, 0, LEAVES }, &Herb::leaf },
	{ { K::Number, "leaves", "leafiness" }, &Herb::leaves },
	{ { K::Number, "leafSize", "leaf size" }, &Herb::leafSize },
	{ { K::Number, "spread", "spread" }, &Herb::spread },
	{ { K::Number, "droop", "droop" }, &Herb::droop },
	{ { K::Colour, "green", "leaf" }, &Herb::green },
	{ { K::Colour, "dry", "dry, ripe" }, &Herb::dry },
	{ { K::Colour, "stem", "stem" }, &Herb::stem },
	{ { K::Choice, "bloom", "flower", 0, 0, BLOOMS }, &Herb::bloom },
	{ { K::Colour, "petal", "petal" }, &Herb::petal },
	{ { K::Colour, "eye", "eye" }, &Herb::eye },
	{ { K::Number, "bloomSize", "flower size" }, &Herb::bloomSize },
	{ { K::Number, "blooms", "flowers" }, &Herb::blooms },
	{ { K::Choice, "ear", "ear", 0, 0, EARS }, &Herb::ear },
	{ { K::Colour, "grain", "grain" }, &Herb::grain },
	{ { K::Choice, "fruit", "fruit", 0, 0, FRUITS }, &Herb::fruit },
	{ { K::Colour, "fruitColour", "fruit" }, &Herb::fruitColour },
	{ { K::Number, "fruitSize", "fruit size" }, &Herb::fruitSize },
	{ { K::Number, "fruits", "fruits" }, &Herb::fruits },
	{ { K::Choice, "root", "root", 0, 0, ROOTS }, &Herb::root },
	{ { K::Colour, "rootColour", "root" }, &Herb::rootColour },
	{ { K::Choice, "cap", "cap", 0, 0, CAPS }, &Herb::cap },
	{ { K::Colour, "capColour", "cap" }, &Herb::capColour },
	{ { K::Colour, "spots", "spots (black: none)" }, &Herb::spots },
};

[[noreturn]] void refuse(const std::string &herb, const std::string &why)
{
	err::fail(errors::BadHerb, { .detail = (herb.empty() ? std::string("a herb") : herb) + ": " + why });
}

std::string hex(uint32_t c)
{
	char buf[8];
	std::snprintf(buf, sizeof buf, "#%06x", c & 0xffffff);
	return buf;
}

uint32_t colourOf(const std::string &herb, const char *field, const Json::Value &v)
{
	const std::string s = v.isString() ? v.asString() : "";
	if (s.size() != 7 || s[0] != '#' || !std::all_of(s.begin() + 1, s.end(), [](char c) { return std::isxdigit((unsigned char)c); }))
		refuse(herb, std::string(field) + " is a colour, \"#rrggbb\"");
	return (uint32_t)std::stoul(s.substr(1), nullptr, 16);
}

} // namespace

const std::vector<Gene> &genes()
{
	static const std::vector<Gene> out = [] {
		std::vector<Gene> g;
		for (const Field &f : FIELDS)
			g.push_back(f.gene);
		return g;
	}();
	return out;
}

Herb readHerb(const Json::Value &v)
{
	Herb h;
	if (!v.isObject())
		refuse("", "is an object");
	h.id = v.get("id", "").asString();
	if (h.id.empty() || !std::all_of(h.id.begin(), h.id.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }))
		refuse(h.id, "its id is lower case letters, digits and _");
	h.name = v.get("name", "").asString();
	if (v.isMember("game")) {
		if (!v["game"].isObject())
			refuse(h.id, "game is an object (the crop table's own fields)");
		h.game = v["game"];
	}
	for (const std::string &key : v.getMemberNames()) {
		if (key == "id" || key == "name" || key == "game")
			continue;
		const auto f = std::find_if(FIELDS.begin(), FIELDS.end(), [&](const Field &f) { return key == f.gene.id; });
		if (f == FIELDS.end())
			refuse(h.id, "no gene called " + key);
		const Json::Value &x = v[key];
		const Gene &g = f->gene;
		std::visit([&](auto m) {
			using T = std::remove_cvref_t<decltype(h.*m)>;
			if constexpr (std::is_same_v<T, float> || std::is_same_v<T, int>) {
				if (!x.isNumeric() || x.asFloat() < g.lo || x.asFloat() > g.hi || (std::is_same_v<T, int> && !x.isIntegral()))
					refuse(h.id, key + " is a number from " + std::to_string(g.lo) + " to " + std::to_string(g.hi));
				h.*m = (T)x.asFloat();
			} else if constexpr (std::is_same_v<T, uint32_t>)
				h.*m = colourOf(h.id, g.id, x);
			else {
				const auto c = std::find_if(g.choices.begin(), g.choices.end(), [&](const char *n) { return x.isString() && x.asString() == n; });
				if (c == g.choices.end())
					refuse(h.id, key + " is one of its choices, not " + x.toStyledString());
				h.*m = (T)(c - g.choices.begin());
			}
		}, f->member);
	}
	if (h.width != 1 && h.width != 2 && h.width != 4)
		refuse(h.id, "width is 1, 2 or 4 spots");
	if (h.name.empty()) {
		h.name = h.id;
		std::replace(h.name.begin(), h.name.end(), '_', ' ');
		h.name[0] = (char)std::toupper((unsigned char)h.name[0]);
	}
	return h;
}

std::vector<Herb> read(const Json::Value &table)
{
	if (!table["herbs"].isArray())
		refuse("", "herbs.json is { herbs: [ … ] }");
	std::vector<Herb> out;
	for (const Json::Value &v : table["herbs"])
		out.push_back(readHerb(v));
	return out;
}

Json::Value writeAll(const Herb &h)
{
	Json::Value v = write(h);
	for (const Field &f : FIELDS)
		std::visit([&](auto m) {
			using T = std::remove_cvref_t<decltype(h.*m)>;
			if constexpr (std::is_same_v<T, float>)
				v[f.gene.id] = std::round(h.*m * 1000) / 1000;
			else if constexpr (std::is_same_v<T, int>)
				v[f.gene.id] = h.*m;
			else if constexpr (std::is_same_v<T, uint32_t>)
				v[f.gene.id] = hex(h.*m);
			else
				v[f.gene.id] = f.gene.choices[(size_t)(h.*m)];
		}, f.member);
	return v;
}

Json::Value write(const Herb &h)
{
	static const Herb plain;
	Json::Value v;
	v["id"] = h.id;
	v["name"] = h.name;
	for (const Field &f : FIELDS)
		std::visit([&](auto m) {
			using T = std::remove_cvref_t<decltype(h.*m)>;
			if (h.*m == plain.*m && std::string(f.gene.id) != "habit")
				return;
			if constexpr (std::is_same_v<T, float>)
				v[f.gene.id] = std::round(h.*m * 1000) / 1000;
			else if constexpr (std::is_same_v<T, int>)
				v[f.gene.id] = h.*m;
			else if constexpr (std::is_same_v<T, uint32_t>)
				v[f.gene.id] = hex(h.*m);
			else
				v[f.gene.id] = f.gene.choices[(size_t)(h.*m)];
		}, f.member);
	if (!h.game.empty())
		v["game"] = h.game;
	return v;
}

} // namespace herbgen
