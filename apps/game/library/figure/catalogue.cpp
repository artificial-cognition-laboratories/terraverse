// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/figure/catalogue.h"
#include <json/json.h>
#include <fstream>
#include <sstream>

namespace figure {

const std::array<const char *, 15> CYCLE_ROLES = { "walk", "jog", "run", "sprint", "walk_back", "jog_back", "walk_right",
	"walk_left", "jog_right", "jog_left", "crouch", "crouch_run", "crouch_back", "crouch_right", "crouch_left" };
const std::array<const char *, 6> CLIP_ROLES = { "jump", "punch_right", "punch_left", "kick_right", "kick_left",
	"flying_kick" };

namespace {

// Reading motion.json, each fault named by where in it it is.
namespace read {
const Json::Value &field(const Json::Value &v, const char *key, const std::string &at);
float number(const Json::Value &v, const char *key, const std::string &at);
int whole(const Json::Value &v, const char *key, const std::string &at);
std::string text(const Json::Value &v, const char *key, const std::string &at);
Frame frame(const Json::Value &v, const std::string &at);
Down down(const Json::Value &v, const std::string &at);
Cycle cycle(const Json::Value &v, const std::string &at);
Clip clip(const Json::Value &v, const std::string &at);
template <typename T, typename F> std::map<std::string, Catalogue::Role<T>> roles(const Json::Value &v, const std::string &at, F one);
} // namespace read

template <typename T, size_t N> void require(const std::map<std::string, Catalogue::Role<T>> &got,
		const std::array<const char *, N> &roles, const std::string &where);

} // namespace

Catalogue Catalogue::load(const std::string &path, Whole whole)
{
	std::ifstream in(path, std::ios::binary);
	if (!in)
		throw CatalogueError(path + ": can't be read (the figure's moves: bun bake:motion writes it)");
	std::ostringstream text;
	text << in.rdbuf();
	return parse(text.str(), path, whole);
}

Catalogue Catalogue::parse(const std::string &text, const std::string &where, Whole whole)
{
	Json::Value root;
	std::string errors;
	const std::unique_ptr<Json::CharReader> reader(Json::CharReaderBuilder().newCharReader());
	if (!reader->parse(text.data(), text.data() + text.size(), &root, &errors))
		throw CatalogueError(where + ": not JSON: " + errors);
	if (!root.isObject())
		throw CatalogueError(where + ": not an object");
	const Json::Value &joints = read::field(root, "joints", where);
	if (!joints.isArray() || joints.size() != JOINTS)
		throw CatalogueError(where + ": joints: " + std::to_string(JOINTS) + " wanted");
	if (read::whole(root, "phases", where) != PHASES)
		throw CatalogueError(where + ": phases: " + std::to_string(PHASES) + " wanted");
	Catalogue c;
	c.m_cycles = read::roles<Cycle>(read::field(root, "cycles", where), where + ": cycles", read::cycle);
	c.m_clips = read::roles<Clip>(read::field(root, "clips", where), where + ": clips", read::clip);
	if (whole == Whole::REQUIRED) {
		require(c.m_cycles, CYCLE_ROLES, where + ": cycles");
		require(c.m_clips, CLIP_ROLES, where + ": clips");
	}
	return c;
}

const Cycle &Catalogue::cycle(const std::string &role) const
{
	const Role<Cycle> &r = m_cycles.at(role);
	return r.variants.at(r.chosen);
}

const Clip &Catalogue::clip(const std::string &role) const
{
	const Role<Clip> &r = m_clips.at(role);
	return r.variants.at(r.chosen);
}

Catalogue Catalogue::choosing(const std::string &role, const std::string &variant) const
{
	Catalogue next = *this;
	const auto pick = [&](auto &roles) {
		auto r = roles.find(role);
		if (r == roles.end())
			return false;
		if (!r->second.variants.count(variant))
			throw CatalogueError(role + " has no variant " + variant);
		r->second.chosen = variant;
		return true;
	};
	if (!pick(next.m_cycles) && !pick(next.m_clips))
		throw CatalogueError("no move " + role);
	return next;
}

Catalogue Catalogue::with(const Catalogue &more) const
{
	Catalogue next = *this;
	const auto add = [](auto &into, const auto &from) {
		for (const auto &[role, r] : from) {
			auto have = into.find(role);
			if (have == into.end())
				into.emplace(role, r);
			else
				have->second.variants.insert(r.variants.begin(), r.variants.end()); // (a name it has stays its own)
		}
	};
	add(next.m_cycles, more.m_cycles);
	add(next.m_clips, more.m_clips);
	return next;
}

Catalogue Catalogue::without(const std::string &role, const std::string &variant) const
{
	Catalogue next = *this;
	const auto drop = [&](auto &roles) {
		auto r = roles.find(role);
		if (r == roles.end() || !r->second.variants.count(variant))
			return false;
		if (r->second.variants.size() == 1)
			throw CatalogueError(role + " has only " + variant + ": nothing would be left to play");
		r->second.variants.erase(variant);
		if (r->second.chosen == variant)
			r->second.chosen = r->second.variants.begin()->first;
		return true;
	};
	if (!drop(next.m_cycles) && !drop(next.m_clips))
		throw CatalogueError("no " + role + "/" + variant);
	return next;
}

Library::Library(Catalogue first) :
	m_current(std::make_shared<const Catalogue>(std::move(first)))
{}

void Library::choose(const std::string &role, const std::string &variant)
{
	replace(m_current->choosing(role, variant));
}

void Library::replace(Catalogue next)
{
	m_current = std::make_shared<const Catalogue>(std::move(next));
}

namespace {

const Json::Value &read::field(const Json::Value &v, const char *key, const std::string &at)
{
	if (!v.isObject() || !v.isMember(key))
		throw CatalogueError(at + ": no " + key);
	return v[key];
}

float read::number(const Json::Value &v, const char *key, const std::string &at)
{
	const Json::Value &f = field(v, key, at);
	if (!f.isNumeric())
		throw CatalogueError(at + ": " + key + " isn't a number");
	return f.asFloat();
}

int read::whole(const Json::Value &v, const char *key, const std::string &at)
{
	const Json::Value &f = field(v, key, at);
	if (!f.isInt())
		throw CatalogueError(at + ": " + key + " isn't a whole number");
	return f.asInt();
}

std::string read::text(const Json::Value &v, const char *key, const std::string &at)
{
	const Json::Value &f = field(v, key, at);
	if (!f.isString())
		throw CatalogueError(at + ": " + key + " isn't text");
	return f.asString();
}

Frame read::frame(const Json::Value &v, const std::string &at)
{
	if (!v.isArray() || v.size() != JOINTS)
		throw CatalogueError(at + ": " + std::to_string(JOINTS) + " joints wanted");
	Frame f;
	for (int j = 0; j < JOINTS; j++) {
		const Json::Value &p = v[j];
		if (!p.isArray() || p.size() != 3 || !p[0].isNumeric() || !p[1].isNumeric() || !p[2].isNumeric())
			throw CatalogueError(at + ": joint " + std::to_string(j) + " isn't [x, y, z]");
		for (int k = 0; k < 3; k++)
			f[j][k] = p[k].asFloat();
	}
	return f;
}

Down read::down(const Json::Value &v, const std::string &at)
{
	if (!v.isArray() || v.size() != 2 || !v[0].isBool() || !v[1].isBool())
		throw CatalogueError(at + ": down isn't [right, left]");
	return { v[0].asBool(), v[1].asBool() };
}

Cycle read::cycle(const Json::Value &v, const std::string &at)
{
	Cycle c{ number(v, "pace", at), number(v, "period", at), whole(v, "strides", at), number(v, "way", at), {}, {}, text(v, "about", at),
		v.isMember("score") ? number(v, "score", at) : -1.f, v.isMember("notes") ? text(v, "notes", at) : std::string() };
	const Json::Value &phases = field(v, "phases", at), &down = field(v, "down", at);
	if (!phases.isArray() || phases.size() != PHASES || !down.isArray() || down.size() != PHASES)
		throw CatalogueError(at + ": " + std::to_string(PHASES) + " phases wanted");
	for (int p = 0; p < PHASES; p++) {
		c.at[p] = frame(phases[p], at + ": phase " + std::to_string(p));
		c.down[p] = read::down(down[p], at + ": phase " + std::to_string(p));
	}
	return c;
}

Clip read::clip(const Json::Value &v, const std::string &at)
{
	const Json::Value &frames = field(v, "frames", at), &down = field(v, "down", at);
	if (!frames.isArray() || frames.size() < 2 || !down.isArray() || down.size() != frames.size())
		throw CatalogueError(at + ": frames and down, as many of each, at least 2");
	Clip c{ number(v, "fps", at), (int)frames.size(), whole(v, "off", at), whole(v, "back", at), whole(v, "hit", at),
		number(v, "pace", at), {}, {}, text(v, "about", at), v.isMember("score") ? number(v, "score", at) : -1.f,
		v.isMember("notes") ? text(v, "notes", at) : std::string() };
	for (int f = 0; f < c.frames; f++) {
		c.at.push_back(frame(frames[f], at + ": frame " + std::to_string(f)));
		c.down.push_back(read::down(down[f], at + ": frame " + std::to_string(f)));
	}
	if (c.off < 0 || c.off >= c.frames || c.back < 0 || c.back >= c.frames || c.hit >= c.frames)
		throw CatalogueError(at + ": off, back or hit past its frames");
	return c;
}

template <typename T, typename F>
std::map<std::string, Catalogue::Role<T>> read::roles(const Json::Value &v, const std::string &at, F one)
{
	if (!v.isObject())
		throw CatalogueError(at + ": not an object");
	std::map<std::string, Catalogue::Role<T>> out;
	for (const std::string &name : v.getMemberNames()) {
		const std::string here = at + ": " + name;
		const Json::Value &chosen = field(v[name], "chosen", here), &variants = field(v[name], "variants", here);
		if (!chosen.isString() || !variants.isObject())
			throw CatalogueError(here + ": chosen (a name) and variants (an object) wanted");
		Catalogue::Role<T> role{ chosen.asString(), {} };
		for (const std::string &variant : variants.getMemberNames())
			role.variants.emplace(variant, one(variants[variant], here + ": " + variant));
		if (!role.variants.count(role.chosen))
			throw CatalogueError(here + ": chosen " + role.chosen + " isn't one of its variants");
		out.emplace(name, std::move(role));
	}
	return out;
}

template <typename T, size_t N> void require(const std::map<std::string, Catalogue::Role<T>> &got,
		const std::array<const char *, N> &roles, const std::string &where)
{
	for (const char *role : roles)
		if (!got.count(role))
			throw CatalogueError(where + ": no " + role + " (the figure plays it)");
}

} // namespace

} // namespace figure
