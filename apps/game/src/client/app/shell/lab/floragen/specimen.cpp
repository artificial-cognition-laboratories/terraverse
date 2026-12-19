// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/floragen/specimen.h"
#include "src/client/app/shell/lab/floragen/ground.h"
#include "src/engine/build/define/species/species.h"
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace lab::floragen {

namespace {

using flora::fix;

double real(fix v) { return v / (double)flora::ONE; }
fix fixedIn(const Json::Value &json, const char *field, double lo, double hi);

} // namespace

namespace specimen {

Json::Value json(const Specimen &s)
{
	Json::Value out;
	out["lineage"] = species::json(s.lineage);
	out["site"] = siteJson(s.site);
	out["life"]["age"] = real(s.life.age);
	out["life"]["season"] = real(s.life.season);
	out["individual"] = (Json::UInt)s.individual;
	out["ground"]["shape"] = ground::shapes().at((size_t)s.ground.shape).id;
	out["ground"]["steep"] = s.ground.steep;
	return out;
}

Specimen read(const Json::Value &json)
{
	if (!json.isObject() || !json["lineage"].isObject())
		throw std::runtime_error("a specimen is { lineage, site, life, individual, ground }");
	Specimen s;
	try {
		s.lineage = species::lineage(json["lineage"]);
	} catch (const std::invalid_argument &e) {
		throw std::runtime_error(e.what());
	}
	s.site = site(json["site"]);
	if (!json["life"].isObject())
		throw std::runtime_error("a specimen has its life, { age, season }");
	s.life.age = fixedIn(json["life"], "age", 0, 1);
	s.life.season = fixedIn(json["life"], "season", 0, 1);
	if (!json["individual"].isUInt())
		throw std::runtime_error("a specimen's individual is a whole number");
	s.individual = json["individual"].asUInt();
	// (a specimen kept before it had ground stood on the flat)
	if (json.isMember("ground")) {
		const Json::Value &g = json["ground"];
		if (!g.isObject() || !g["shape"].isString() || !g["steep"].isNumeric() || !(g["steep"].asDouble() >= 0 && g["steep"].asDouble() <= 1))
			throw std::runtime_error("a specimen's ground is { shape, steep (0..1) }");
		s.ground = { ground::shapeOf(g["shape"].asString()), g["steep"].asDouble() };
	}
	return s;
}

Json::Value siteJson(const flora::Site &site)
{
	Json::Value out;
	out["heat"] = real(site.heat);
	out["wet"] = real(site.wet);
	out["season"] = real(site.season);
	out["fertility"] = real(site.fertility);
	out["sand"] = real(site.sand);
	out["clay"] = real(site.clay);
	out["stones"] = real(site.stones);
	out["depth"] = site.depth;
	out["wind"] = real(site.wind);
	out["slope"] = real(site.slope);
	out["upset"] = real(site.upset);
	out["bank"] = site.bank;
	out["light"] = real(site.light);
	return out;
}

flora::Site site(const Json::Value &json)
{
	if (!json.isObject() || !json["bank"].isBool() || !json["depth"].isInt())
		throw std::runtime_error("a site is { heat, wet, season, fertility, sand, clay, stones, depth, wind, slope, upset, bank, light }");
	flora::Site s;
	s.heat = fixedIn(json, "heat", -1, 1);
	s.wet = fixedIn(json, "wet", -1, 1);
	s.season = fixedIn(json, "season", -1, 1);
	s.fertility = fixedIn(json, "fertility", 0, 1);
	s.sand = fixedIn(json, "sand", 0, 1);
	s.clay = fixedIn(json, "clay", 0, 1);
	s.stones = fixedIn(json, "stones", 0, 1);
	s.wind = fixedIn(json, "wind", 0, 1);
	s.slope = fixedIn(json, "slope", 0, 4);
	s.upset = fixedIn(json, "upset", 0, 1);
	s.light = fixedIn(json, "light", 0, 1);
	s.depth = json["depth"].asInt();
	if (s.depth < 0 || s.depth > 64)
		throw std::runtime_error("a site's depth is 0 to 64 blocks");
	s.bank = json["bank"].asBool();
	return s;
}

uint64_t hash(const Specimen &s)
{
	// (its whole text: what's written is what tells two apart)
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	const std::string text = Json::writeString(writer, json(s));
	uint64_t h = 1469598103934665603ull; // FNV-1a
	for (const unsigned char c : text)
		h = (h ^ c) * 1099511628211ull;
	return h;
}

flora::Traits traits(const Specimen &s)
{
	return flora::traits(s.lineage, s.site, s.life);
}

} // namespace specimen

namespace {

fix fixedIn(const Json::Value &json, const char *field, double lo, double hi)
{
	if (!json[field].isNumeric())
		throw std::runtime_error(std::string("'") + field + "' is a number");
	const double v = json[field].asDouble();
	if (!(v >= lo && v <= hi))
		throw std::runtime_error(std::string("'") + field + "' is out of range (" + std::to_string(lo) + " to " + std::to_string(hi) + ")");
	return (fix)std::llround(v * flora::ONE);
}

} // namespace

} // namespace lab::floragen
