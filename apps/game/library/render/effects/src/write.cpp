// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/effects/src/read.h"
#include "library/render/effects/src/names.h"
#include <json/json.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

// Effects written back out: as JSON, and as text a person edits (the lab's)
namespace effects::read {

using names::BLENDS;
using names::COLLIDES;
using names::DEGREES;
using names::SHAPES;
using names::nameOf;

namespace {

Json::Value curveJson(const Curve &c);
Json::Value gradientJson(const Gradient &g);
Json::Value rangeJson(Range r);
std::string hex(v3f linear);
// A value written as text: an object a field a line, indented `depth` tabs, in ORDER; anything else on one line
std::string written(const Json::Value &v, int depth);
std::string inline_(const Json::Value &v);
// The order a person reads an effect's fields in (an emitter's: what it throws, from where, then how they fly), an
// object's by whether it's the effect's
constexpr const char *EFFECT_ORDER[] = { "name", "life", "loop", "light", "emitters" };
constexpr const char *ORDER[] = { "shape", "radius", "sweep", "angle", "length", "flicker", "rate", "burst", "from", "until", "speed",
	"along", "inherit", "life", "size", "grow", "colour", "emission", "blend", "forces", "gravity", "drag", "churn",
	"churnSize", "swirl", "pull", "collide", "bounce", "intensity", "fade" };

} // namespace

Json::Value json(const EffectDef &def)
{
	const EmitterDef base;
	const Forces still;
	Json::Value v;
	v["name"] = def.name;
	v["life"] = def.life;
	if (def.loop)
		v["loop"] = true;
	if (def.light.radius > 0) {
		const LightDef still;
		Json::Value l;
		l["colour"] = hex(def.light.rgb);
		l["radius"] = def.light.radius;
		l["intensity"] = curveJson(def.light.intensity);
		if (def.light.fade != still.fade)
			l["fade"] = def.light.fade;
		v["light"] = l;
	}
	v["emitters"] = Json::arrayValue;
	for (const EmitterDef &e : def.emitters) {
		Json::Value o;
		o["shape"] = nameOf(e.shape, SHAPES);
		const auto put = [&](const char *key, float value, float fallback) {
			if (value != fallback)
				o[key] = value;
		};
		put("radius", e.radius, base.radius);
		put("angle", e.angle / DEGREES, base.angle / DEGREES);
		put("length", e.length, base.length);
		put("sweep", e.radius_to, base.radius_to);
		if (e.shape == Shape::Bolt)
			put("flicker", e.flicker, base.flicker);
		put("rate", e.rate, base.rate);
		if (e.burst != base.burst)
			o["burst"] = e.burst;
		put("from", e.from, base.from);
		put("until", e.until, base.until);
		o["speed"] = rangeJson(e.speed);
		put("along", e.along, base.along);
		put("inherit", e.inherit, base.inherit);
		o["life"] = rangeJson(e.life);
		o["size"] = rangeJson(e.size);
		o["grow"] = curveJson(e.grow);
		o["colour"] = gradientJson(e.colour);
		o["emission"] = curveJson(e.emission);
		o["blend"] = nameOf(e.blend, BLENDS);
		Json::Value f(Json::objectValue);
		const auto force = [&](const char *key, float value, float fallback) {
			if (value != fallback)
				f[key] = value;
		};
		force("gravity", e.forces.gravity, still.gravity);
		force("drag", e.forces.drag, still.drag);
		force("churn", e.forces.churn, still.churn);
		force("churnSize", e.forces.churn_size, still.churn_size);
		force("swirl", e.forces.swirl, still.swirl);
		force("pull", e.forces.pull, still.pull);
		if (!f.empty())
			o["forces"] = f;
		if (e.collide != base.collide) {
			o["collide"] = nameOf(e.collide, COLLIDES);
			put("bounce", e.bounce, base.bounce);
		}
		v["emitters"].append(o);
	}
	return v;
}

std::string file(const std::vector<EffectDef> &defs)
{
	std::string out = "{\n\t\"effects\": [\n";
	for (size_t i = 0; i < defs.size(); i++)
		out += written(json(defs[i]), 2) + (i + 1 < defs.size() ? ",\n" : "\n");
	return out + "\t]\n}\n";
}

std::string text(const EffectDef &def)
{
	return written(json(def), 0) + "\n";
}

namespace {

Json::Value curveJson(const Curve &c)
{
	if (c.size() == 1)
		return c[0].value;
	Json::Value out(Json::arrayValue);
	for (const Key &k : c) {
		Json::Value pair(Json::arrayValue);
		pair.append(k.at);
		pair.append(k.value);
		out.append(pair);
	}
	return out;
}

Json::Value gradientJson(const Gradient &g)
{
	if (g.size() == 1)
		return hex(g[0].rgb);
	Json::Value out(Json::arrayValue);
	for (const ColourKey &k : g) {
		Json::Value pair(Json::arrayValue);
		pair.append(k.at);
		pair.append(hex(k.rgb));
		out.append(pair);
	}
	return out;
}

Json::Value rangeJson(Range r)
{
	if (r.least == r.most)
		return r.least;
	Json::Value out(Json::arrayValue);
	out.append(r.least);
	out.append(r.most);
	return out;
}

std::string written(const Json::Value &v, int depth)
{
	const std::string in(depth, '\t'), deeper(depth + 1, '\t');
	if (v.isArray() && !v.empty() && v[0].isObject()) {
		std::string out = in + "[\n";
		for (Json::ArrayIndex i = 0; i < v.size(); i++)
			out += written(v[i], depth + 1) + (i + 1 < v.size() ? ",\n" : "\n");
		return out + in + "]";
	}
	if (!v.isObject() || v.empty())
		return in + inline_(v);
	std::vector<std::string> keys;
	const auto ordered = [&](const auto &order) {
		for (const char *k : order)
			if (v.isMember(k))
				keys.push_back(k);
	};
	if (v.isMember("emitters"))
		ordered(EFFECT_ORDER);
	else
		ordered(ORDER);
	for (const std::string &k : v.getMemberNames())
		if (std::find(keys.begin(), keys.end(), k) == keys.end())
			keys.push_back(k);
	std::string out = in + "{\n";
	for (size_t i = 0; i < keys.size(); i++) {
		const Json::Value &f = v[keys[i]];
		const bool block = (f.isObject() && f.size() > 2) || (f.isArray() && !f.empty() && f[0].isObject());
		out += deeper + "\"" + keys[i] + "\": " +
				(block ? written(f, depth + 1).substr(depth + 1) : inline_(f)) + (i + 1 < keys.size() ? ",\n" : "\n");
	}
	return out + in + "}";
}

std::string inline_(const Json::Value &v)
{
	if (v.isArray()) {
		std::string out = "[";
		for (Json::ArrayIndex i = 0; i < v.size(); i++)
			out += (i ? ", " : "") + inline_(v[i]);
		return out + "]";
	}
	if (v.isObject()) {
		std::string out = "{ ";
		bool first = true;
		for (const std::string &k : v.getMemberNames()) {
			out += (first ? "" : ", ") + ("\"" + k + "\": ") + inline_(v[k]);
			first = false;
		}
		return out + " }";
	}
	if (v.isDouble()) {
		char n[32];
		std::snprintf(n, sizeof n, "%.4g", v.asDouble()); // (a float's 0.6 is 0.600000024 as a double)
		return n;
	}
	Json::StreamWriterBuilder w;
	w["indentation"] = "";
	return Json::writeString(w, v);
}

std::string hex(v3f linear)
{
	const auto srgb = [](float c) {
		c = std::clamp(c, 0.f, 1.f);
		const float s = c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1 / 2.4f) - 0.055f;
		return (unsigned)std::lround(s * 255);
	};
	char out[8];
	std::snprintf(out, sizeof out, "#%02x%02x%02x", srgb(linear.X), srgb(linear.Y), srgb(linear.Z));
	return out;
}

} // namespace

} // namespace effects::read
