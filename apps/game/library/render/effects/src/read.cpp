// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/effects/src/read.h"
#include "library/platform/error/error.h"
#include "library/render/effects/errors.gen.h"
#include "library/render/effects/src/names.h"
#include <json/json.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <set>
#include <utility>

namespace effects::read {

using names::BLENDS;
using names::COLLIDES;
using names::DEGREES;
using names::SHAPES;

namespace {

// What a reader's given: the value, and where it is for a refusal
struct At
{
	const Json::Value &v;
	std::string where;
};

[[noreturn]] void refuse(const std::string &where, const std::string &why);
void only(const At &at, std::initializer_list<const char *> keys);
float number(const At &at, const char *key, float fallback, float least, float most);
Range range(const At &at, const char *key, Range fallback, float least, float most);
Curve curve(const At &at, const char *key, Curve fallback);
Gradient gradient(const At &at, const char *key, Gradient fallback);
v3f colour(const Json::Value &v, const std::string &where);
template <class E, size_t N>
E named(const At &at, const char *key, E fallback, const std::pair<E, const char *> (&table)[N]);
Forces forces(const At &at);
EmitterDef emitter(const At &at);
LightDef light(const At &at);

} // namespace

EffectDef effect(const Json::Value &v, const std::string &where)
{
	const At at{ v, where };
	only(at, { "name", "life", "loop", "light", "emitters" });
	EffectDef def;
	if (!v["name"].isString() || v["name"].asString().empty())
		refuse(where, "needs a \"name\"");
	def.name = v["name"].asString();
	const std::string named = where + " (" + def.name + ")";
	def.life = number({ v, named }, "life", def.life, 0.01f, 600);
	if (v.isMember("loop")) {
		if (!v["loop"].isBool())
			refuse(named, "\"loop\" is true or false");
		def.loop = v["loop"].asBool();
	}
	if (v.isMember("light"))
		def.light = light({ v["light"], named + ": light" });
	const Json::Value &list = v["emitters"];
	if (!list.isArray() || list.empty())
		refuse(named, "needs \"emitters\", a list of at least one");
	for (Json::ArrayIndex i = 0; i < list.size(); i++)
		def.emitters.push_back(emitter({ list[i], named + ": emitters[" + std::to_string(i) + "]" }));
	return def;
}

std::vector<EffectDef> file(const std::string &text, const std::string &where)
{
	Json::Value root;
	std::string errors;
	const std::unique_ptr<Json::CharReader> reader(Json::CharReaderBuilder().newCharReader());
	if (!reader->parse(text.data(), text.data() + text.size(), &root, &errors))
		refuse(where, "isn't JSON: " + errors);
	only({ root, where }, { "effects" });
	const Json::Value &list = root["effects"];
	if (!list.isArray())
		refuse(where, "needs \"effects\", a list");
	std::vector<EffectDef> out;
	std::set<std::string> seen;
	for (Json::ArrayIndex i = 0; i < list.size(); i++) {
		EffectDef def = effect(list[i], where + ": effects[" + std::to_string(i) + "]");
		if (!seen.insert(def.name).second)
			refuse(where, "has \"" + def.name + "\" twice");
		out.push_back(std::move(def));
	}
	return out;
}

namespace {

void refuse(const std::string &where, const std::string &why)
{
	err::fail(errors::BadDef, { .detail = where + ": " + why });
}

void only(const At &at, std::initializer_list<const char *> keys)
{
	if (!at.v.isObject())
		refuse(at.where, "isn't an object");
	for (const std::string &k : at.v.getMemberNames())
		if (std::none_of(keys.begin(), keys.end(), [&](const char *known) { return k == known; }))
			refuse(at.where, "has a field it can't: \"" + k + "\"");
}

float number(const At &at, const char *key, float fallback, float least, float most)
{
	if (!at.v.isMember(key))
		return fallback;
	const Json::Value &f = at.v[key];
	if (!f.isNumeric())
		refuse(at.where, std::string("\"") + key + "\" is a number");
	const float n = f.asFloat();
	if (!std::isfinite(n) || n < least || n > most)
		refuse(at.where, std::string("\"") + key + "\" is from " + std::to_string(least) + " to " + std::to_string(most));
	return n;
}

// A range is [least, most], or one number for both
Range range(const At &at, const char *key, Range fallback, float least, float most)
{
	if (!at.v.isMember(key))
		return fallback;
	const Json::Value &f = at.v[key];
	if (f.isNumeric()) {
		const float n = number(at, key, 0, least, most);
		return { n, n };
	}
	if (!f.isArray() || f.size() != 2)
		refuse(at.where, std::string("\"") + key + "\" is a number, or [least, most]");
	const Json::Value pair = [&] {
		Json::Value o;
		o["least"] = f[0];
		o["most"] = f[1];
		return o;
	}();
	const std::string where = at.where + ": " + key;
	const Range r{ number({ pair, where }, "least", 0, least, most), number({ pair, where }, "most", 0, least, most) };
	if (r.most < r.least)
		refuse(where, "its most is below its least");
	return r;
}

// A curve is a number (held), or [[at, value], ...] in order of at
Curve curve(const At &at, const char *key, Curve fallback)
{
	if (!at.v.isMember(key))
		return fallback;
	const Json::Value &f = at.v[key];
	const std::string where = at.where + ": " + key;
	if (f.isNumeric())
		return { { 0, number(at, key, 0, -1000, 1000) } };
	if (!f.isArray() || f.empty())
		refuse(where, "is a number, or a list of [at, value]");
	Curve out;
	for (const Json::Value &k : f) {
		if (!k.isArray() || k.size() != 2 || !k[0].isNumeric() || !k[1].isNumeric())
			refuse(where, "each key is [at, value]");
		const Key key{ k[0].asFloat(), k[1].asFloat() };
		if (key.at < 0 || key.at > 1 || (!out.empty() && key.at < out.back().at))
			refuse(where, "its keys' at run from 0 to 1, in order");
		if (!std::isfinite(key.value) || std::abs(key.value) > 1000)
			refuse(where, "a value is from -1000 to 1000");
		out.push_back(key);
	}
	return out;
}

// A gradient is a colour (held), or [[at, colour], ...] in order of at
Gradient gradient(const At &at, const char *key, Gradient fallback)
{
	if (!at.v.isMember(key))
		return fallback;
	const Json::Value &f = at.v[key];
	const std::string where = at.where + ": " + key;
	if (f.isString())
		return { { 0, colour(f, where) } };
	if (!f.isArray() || f.empty())
		refuse(where, "is a colour, or a list of [at, colour]");
	Gradient out;
	for (const Json::Value &k : f) {
		if (!k.isArray() || k.size() != 2 || !k[0].isNumeric())
			refuse(where, "each key is [at, \"#rrggbb\"]");
		const ColourKey key{ k[0].asFloat(), colour(k[1], where) };
		if (key.at < 0 || key.at > 1 || (!out.empty() && key.at < out.back().at))
			refuse(where, "its keys' at run from 0 to 1, in order");
		out.push_back(key);
	}
	return out;
}

v3f colour(const Json::Value &v, const std::string &where)
{
	unsigned r, g, b;
	if (!v.isString() || v.asString().size() != 7 || std::sscanf(v.asCString(), "#%2x%2x%2x", &r, &g, &b) != 3)
		refuse(where, "a colour is \"#rrggbb\"");
	const auto linear = [](unsigned c) {
		const float s = (float)c / 255;
		return s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
	};
	return { linear(r), linear(g), linear(b) };
}

template <class E, size_t N>
E named(const At &at, const char *key, E fallback, const std::pair<E, const char *> (&table)[N])
{
	if (!at.v.isMember(key))
		return fallback;
	std::string known;
	for (const auto &[e, name] : table) {
		if (at.v[key].isString() && at.v[key].asString() == name)
			return e;
		known += std::string(known.empty() ? "" : ", ") + name;
	}
	refuse(at.where, std::string("\"") + key + "\" is one of " + known);
}

Forces forces(const At &at)
{
	Forces f;
	if (!at.v.isMember("forces"))
		return f;
	const At in{ at.v["forces"], at.where + ": forces" };
	only(in, { "gravity", "drag", "churn", "churnSize", "swirl", "pull" });
	f.gravity = number(in, "gravity", f.gravity, -200, 200);
	f.drag = number(in, "drag", f.drag, 0, 100);
	f.churn = number(in, "churn", f.churn, 0, 500);
	f.churn_size = number(in, "churnSize", f.churn_size, 0.01f, 100);
	f.swirl = number(in, "swirl", f.swirl, -100, 100);
	f.pull = number(in, "pull", f.pull, -500, 500);
	return f;
}

// { colour, radius, intensity (a curve over the effect's life), fade }
LightDef light(const At &at)
{
	if (!at.v.isObject())
		refuse(at.where, "is an object: { colour, radius, intensity, fade }");
	only(at, { "colour", "radius", "intensity", "fade" });
	LightDef l;
	const Gradient g = gradient(at, "colour", { { 0, l.rgb } });
	l.rgb = g.front().rgb;
	l.radius = number(at, "radius", l.radius, 0.1f, 64);
	l.intensity = curve(at, "intensity", l.intensity);
	l.fade = number(at, "fade", l.fade, 0, 10);
	return l;
}

EmitterDef emitter(const At &at)
{
	only(at, { "shape", "radius", "angle", "length", "rate", "burst", "from", "until", "speed", "along", "inherit",
		"life", "size", "grow", "colour", "emission", "blend", "forces", "collide", "bounce", "sweep", "flicker" });
	EmitterDef e;
	e.shape = named(at, "shape", e.shape, SHAPES);
	e.radius = number(at, "radius", e.radius, 0, 100);
	e.angle = number(at, "angle", e.angle / DEGREES, 0, 180) * DEGREES;
	e.length = number(at, "length", e.length, 0, 500);
	e.radius_to = number(at, "sweep", e.radius_to, -1, 200);
	e.flicker = number(at, "flicker", e.flicker, 0.01f, 10);
	e.rate = number(at, "rate", e.rate, 0, 200000);
	e.burst = (uint32_t)number(at, "burst", (float)e.burst, 0, 200000);
	e.from = number(at, "from", e.from, 0, 600);
	e.until = number(at, "until", e.until, -1, 600);
	e.speed = range(at, "speed", e.speed, 0, 500);
	e.along = number(at, "along", e.along, -500, 500);
	e.inherit = number(at, "inherit", e.inherit, -10, 10);
	e.life = range(at, "life", e.life, 0.01f, 60);
	e.size = range(at, "size", e.size, 0.001f, 10);
	e.grow = curve(at, "grow", e.grow);
	e.colour = gradient(at, "colour", e.colour);
	e.emission = curve(at, "emission", e.emission);
	e.blend = named(at, "blend", e.blend, BLENDS);
	e.forces = forces(at);
	e.collide = named(at, "collide", e.collide, COLLIDES);
	e.bounce = number(at, "bounce", e.bounce, 0, 1);
	if (e.rate == 0 && e.burst == 0)
		refuse(at.where, "emits nothing: give it a \"rate\" or a \"burst\"");
	return e;
}

} // namespace

} // namespace effects::read
