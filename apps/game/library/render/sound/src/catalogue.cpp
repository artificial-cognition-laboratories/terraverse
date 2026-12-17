// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/sound/src/catalogue.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <json/json.h>
#include <limits>
#include <memory>
#include <set>
#include <sstream>

namespace sound {

namespace {

// Reading the store: each field checked once, here, and named by where it was when it's wrong.
namespace read {
void only(const Json::Value &v, std::initializer_list<const char *> keys, const std::string &at);
const Json::Value &field(const Json::Value &v, const char *key, const std::string &at);
std::string text(const Json::Value &v, const char *key, const std::string &at);
float number(const Json::Value &v, const char *key, const std::string &at);
std::optional<float> fact(const Json::Value &v, const char *key, const std::string &at);
Matter matter(const Json::Value &v, const std::string &at);
Grain grain(const Json::Value &v, const std::string &at);
Set set(const Json::Value &v, const std::string &at);
} // namespace read

// How far a set's matter is from a place's: squared log ratios of the facts both know. A fact the set names
// and the place doesn't know costs a little, so a set that matches on what's known wins over one that guesses.
float distance(const Matter &set, const Matter &place);

constexpr std::array HOLDS{std::pair{Hold::SOLID, "solid"}, std::pair{Hold::LOOSE, "loose"},
	std::pair{Hold::TURF, "turf"}, std::pair{Hold::FOLIAGE, "foliage"}, std::pair{Hold::PLANT, "plant"},
	std::pair{Hold::LIQUID, "liquid"}};
constexpr float UNKNOWN = 1.0f; // (ln e: as far as a fact off by a factor of e)
constexpr float SAME = 1e-4f;   // matters this near are one (a surface's takes at each force share its facts)

} // namespace

Catalogue Catalogue::open(const std::string &dir)
{
	const std::filesystem::path path = std::filesystem::path(dir) / "sound.json";
	std::ifstream in(path);
	if (!in)
		throw SoundError(path.string() + ": can't be read");
	std::stringstream text;
	text << in.rdbuf();
	Catalogue c = parse(text.str(), path.string());
	for (const Set &s : c.m_sets)
		for (const Grain &g : s.grains)
			if (!std::filesystem::is_regular_file(std::filesystem::path(dir) / g.file))
				throw SoundError(path.string() + ": " + s.event + "/" + s.name + " names " + g.file + ", which isn't there");
	return c;
}

Catalogue Catalogue::parse(const std::string &text, const std::string &where)
{
	Json::Value root;
	std::string errors;
	const std::unique_ptr<Json::CharReader> reader(Json::CharReaderBuilder().newCharReader());
	if (!reader->parse(text.data(), text.data() + text.size(), &root, &errors))
		throw SoundError(where + ": not JSON: " + errors);
	read::only(root, {"version", "note", "sets"}, where);
	if (read::number(root, "version", where) != 1)
		throw SoundError(where + ": version " + root["version"].asString() + ", where 1 is read");
	const Json::Value &sets = read::field(root, "sets", where);
	if (!sets.isArray())
		throw SoundError(where + ": sets isn't a list");
	std::vector<Set> out;
	std::set<std::pair<std::string, std::string>> seen;
	for (Json::ArrayIndex i = 0; i < sets.size(); i++) {
		Set s = read::set(sets[i], where + ": sets[" + std::to_string(i) + "]");
		if (!seen.insert({s.event, s.name}).second)
			throw SoundError(where + ": " + s.event + "/" + s.name + " is there twice");
		out.push_back(std::move(s));
	}
	return Catalogue(std::move(out));
}

const Set *Catalogue::find(std::string_view event, const Matter &matter, float force) const
{
	// the nearest matter first; only among the sets of that matter does force choose (a hard step on sand is
	// still sand, never a soft one on gravel)
	const Set *best = nullptr;
	float nearest = std::numeric_limits<float>::infinity(), closest = nearest;
	for (const Set &s : m_sets) {
		if (s.event != event || s.matter.hold != matter.hold)
			continue;
		const float d = distance(s.matter, matter);
		const float f = std::abs(std::log(std::max(force, 0.01f) / s.force));
		if (d < nearest - SAME || (d < nearest + SAME && f < closest)) {
			nearest = std::min(d, nearest);
			closest = f;
			best = &s;
		}
	}
	return best;
}

std::string_view name(Hold hold)
{
	for (const auto &[h, n] : HOLDS)
		if (h == hold)
			return n;
	throw SoundError("a hold with no name");
}

std::optional<Hold> hold(std::string_view name)
{
	for (const auto &[h, n] : HOLDS)
		if (n == name)
			return h;
	return std::nullopt;
}

namespace {

float distance(const Matter &set, const Matter &place)
{
	float d = 0;
	for (const auto member : {&Matter::grain, &Matter::density, &Matter::hardness}) {
		const std::optional<float> &a = set.*member, &b = place.*member;
		if (a && b)
			d += std::pow(std::log(*a / *b), 2.0f);
		else if (a)
			d += UNKNOWN;
	}
	return d;
}

void read::only(const Json::Value &v, std::initializer_list<const char *> keys, const std::string &at)
{
	if (!v.isObject())
		throw SoundError(at + ": isn't an object");
	for (const std::string &k : v.getMemberNames()) {
		bool known = false;
		for (const char *key : keys)
			known = known || k == key;
		if (!known)
			throw SoundError(at + ": " + k + " isn't a field it has");
	}
}

const Json::Value &read::field(const Json::Value &v, const char *key, const std::string &at)
{
	if (!v.isMember(key))
		throw SoundError(at + ": no " + key);
	return v[key];
}

std::string read::text(const Json::Value &v, const char *key, const std::string &at)
{
	const Json::Value &f = field(v, key, at);
	if (!f.isString() || f.asString().empty())
		throw SoundError(at + ": " + key + " isn't a name");
	return f.asString();
}

float read::number(const Json::Value &v, const char *key, const std::string &at)
{
	const Json::Value &f = field(v, key, at);
	if (!f.isNumeric())
		throw SoundError(at + ": " + key + " isn't a number");
	return f.asFloat();
}

std::optional<float> read::fact(const Json::Value &v, const char *key, const std::string &at)
{
	if (!v.isMember(key))
		return std::nullopt;
	const float f = number(v, key, at);
	if (!(f > 0))
		throw SoundError(at + ": " + key + " must be above 0");
	return f;
}

Matter read::matter(const Json::Value &v, const std::string &at)
{
	only(v, {"hold", "grain", "density", "hardness"}, at);
	const std::string h = text(v, "hold", at);
	const std::optional<Hold> held = hold(h);
	if (!held)
		throw SoundError(at + ": hold " + h + " isn't one of solid, loose, turf, foliage, plant, liquid");
	return Matter{*held, fact(v, "grain", at), fact(v, "density", at), fact(v, "hardness", at)};
}

Grain read::grain(const Json::Value &v, const std::string &at)
{
	// made: how the pipeline made it (model, prompt, seed, cut, score), for people and the debugger
	only(v, {"file", "seconds", "peak", "made"}, at);
	Grain g{text(v, "file", at), number(v, "seconds", at), number(v, "peak", at)};
	if (!(g.seconds > 0))
		throw SoundError(at + ": seconds must be above 0");
	if (g.file.find("..") != std::string::npos || g.file.front() == '/')
		throw SoundError(at + ": " + g.file + " must be a path within the store");
	return g;
}

Set read::set(const Json::Value &v, const std::string &at)
{
	only(v, {"event", "name", "matter", "force", "grains", "note"}, at);
	Set s{text(v, "event", at), text(v, "name", at), matter(field(v, "matter", at), at + ": matter"),
			v.isMember("force") ? number(v, "force", at) : 1.0f, {}};
	if (!(s.force > 0))
		throw SoundError(at + ": force must be above 0");
	const Json::Value &grains = field(v, "grains", at);
	if (!grains.isArray() || grains.empty())
		throw SoundError(at + ": " + s.event + "/" + s.name + " has no grains");
	for (Json::ArrayIndex i = 0; i < grains.size(); i++)
		s.grains.push_back(grain(grains[i], at + ": grains[" + std::to_string(i) + "]"));
	return s;
}

} // namespace

} // namespace sound
