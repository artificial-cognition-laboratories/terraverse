// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/look/look.h"
#include "library/universe/matter/look/errors.gen.h"
#include "library/universe/matter/matter/matter.h"
#include "library/platform/error/error.h"
#include <json/json.h>
#include <algorithm>
#include <fstream>
#include <map>

// The tables read once into materials: each rock, then each material (a rock and its inclusions)
namespace look {

namespace {

[[noreturn]] void bad(const err::Entry &entry, const std::string &why);
Json::Value readFile(const std::string &path);
float number(const Json::Value &v, const char *field, const std::string &where, float lo, float hi);

// Each substance with a look, as it's seen
std::map<std::string, Mineral> looksOf(const matter::Matter &m, const Json::Value &looks);

// Each field of Style, by the name looks.json gives it
constexpr std::pair<const char *, float Style::*> STYLE[] = {
	{ "grain_px", &Style::grain_px }, { "grain_power", &Style::grain_power },
	{ "inclusion_px", &Style::inclusion_px }, { "inclusion_power", &Style::inclusion_power },
	{ "relief", &Style::relief }, { "sheen", &Style::sheen }, { "outline", &Style::outline }, { "noise", &Style::noise },
	{ "coverage", &Style::coverage }, { "vein_scale", &Style::vein_scale },
};

} // namespace

Catalogue Catalogue::load(const std::string &dir)
{
	std::optional<matter::Matter> m;
	try {
		m = matter::Matter::load(dir);
	} catch (const matter::MatterError &e) {
		bad(errors::BadTable, e.what());
	}
	const Json::Value looks = readFile(dir + "/looks.json");
	Catalogue c;
	for (const auto &[id, mineral] : looksOf(*m, looks)) {
		c.mineral_ids_.push_back(id);
		c.minerals_.push_back(mineral);
	}
	c.style_ = styleOf(looks["style"]);
	const Json::Value &raw = m->raw()["blends"];
	const Json::Value materials = readFile(dir + "/materials.json");
	try {
		for (Json::ArrayIndex i = 0; i < raw.size(); i++) {
			const matter::Blend &blend = m->blends()[i];
			Json::Value def;
			def["matrix"] = raw[i]["parts"];
			def["grain"] = blend.grain > 0 ? blend.grain : 0.001; // glass, metal: no grains to see
			def["fabric"] = raw[i].get("fabric", "massive");
			const Entry e{ .id = blend.id, .name = blend.name, .rock = blend.id, .kind = matter::blends::name(blend.kind),
				.material = c.read(def, "blends.json " + blend.id), .strength = blend.strength };
			c.rocks_.push_back(e);
			c.entries_.push_back(e);
		}
		for (const Json::Value &v : materials["materials"]) {
			const std::string id = v["id"].asString();
			const std::string rock = v["rock"].asString();
			const auto in = std::find_if(c.rocks_.begin(), c.rocks_.end(), [&](const Entry &e) { return e.id == rock; });
			c.entries_.push_back({ .id = id, .name = v["name"].asString(), .rock = rock, .kind = "ore",
				.material = c.read(v, "materials.json " + id), .strength = in == c.rocks_.end() ? 0 : in->strength });
		}
	} catch (const err::Error &e) {
		bad(errors::BadTable, e.detail);
	}
	c.covers_ = c.coversOf(readFile(dir + "/covers.json"));
	return c;
}

const Cover *Catalogue::findCover(const std::string &id) const
{
	const auto it = std::find_if(covers_.begin(), covers_.end(), [&](const Cover &k) { return k.id == id; });
	return it == covers_.end() ? nullptr : &*it;
}

std::vector<Cover> Catalogue::coversOf(const Json::Value &table) const
{
	std::vector<Cover> out;
	for (const std::string &id : table["covers"].getMemberNames()) {
		const Json::Value &v = table["covers"][id];
		const std::string where = "covers.json " + id;
		Cover k{ .id = id, .name = v["name"].asString() };
		for (const std::string &part : v["parts"].getMemberNames()) {
			const std::optional<Mineral> min = mineral(part);
			if (!min)
				bad(errors::BadTable, where + ": " + part + " has no look in looks.json");
			k.parts.push_back({ *min, v["parts"][part].asFloat() });
		}
		const std::optional<Growth> growth = growthOf(v["growth"].asString());
		if (k.parts.empty() || !growth || k.name.empty())
			bad(errors::BadTable, where + ": needs a name, parts and a growth (blades, tufts, patches, powder, crystals)");
		k.growth = *growth;
		try {
			k.density = number(v, "density", where, 0.05f, 1);
			k.reach = number(v, "reach", where, 0, 1);
			k.size = number(v, "size", where, 0.5f, 16);
		} catch (const err::Error &e) {
			bad(errors::BadTable, e.detail);
		}
		out.push_back(std::move(k));
	}
	return out;
}

Material Catalogue::read(const Json::Value &def, const std::string &where) const
{
	const auto mineralOf = [&](const std::string &id) {
		const std::optional<Mineral> min = mineral(id);
		if (!min)
			bad(errors::BadMaterial, where + ": " + id + " has no look in looks.json");
		return *min;
	};
	Material out;
	if (def.isMember("matrix")) {
		float total = 0;
		for (const std::string &id : def["matrix"].getMemberNames()) {
			const float share = number(def["matrix"], id.c_str(), where + " matrix", 0.0001f, 1);
			out.matrix.push_back({ mineralOf(id), share });
			total += share;
		}
		if (out.matrix.empty())
			bad(errors::BadMaterial, where + ": its matrix has no minerals");
		for (Material::Part &p : out.matrix)
			p.share /= total;
		out.grain = number(def, "grain", where, 0.0001f, 1000);
		const std::optional<Fabric> fabric = fabricOf(def.get("fabric", "massive").asString());
		if (!fabric)
			bad(errors::BadMaterial, where + ": no fabric called \"" + def["fabric"].asString() + "\"");
		out.fabric = *fabric;
	} else {
		const std::string rock = def["rock"].asString();
		const auto it = std::find_if(rocks_.begin(), rocks_.end(), [&](const Entry &e) { return e.id == rock; });
		if (it == rocks_.end())
			bad(errors::BadMaterial, where + ": needs a matrix, or a blend that blends.json has (not \"" + rock + "\")");
		out = it->material;
	}
	for (const Json::Value &inc : def["inclusions"]) {
		const Mineral min = mineralOf(inc["mineral"].asString());
		const std::optional<Habit> habit = inc.isMember("habit") ? habitOf(inc["habit"].asString()) : min.habit;
		if (!habit)
			bad(errors::BadMaterial, where + ": no habit called \"" + inc["habit"].asString() + "\"");
		out.inclusions.push_back({ .mineral = min, .share = number(inc, "share", where, 0.00001f, 0.95f),
			.size = number(inc, "size", where, 0.01f, 2000), .habit = *habit,
			.cluster = inc.isMember("cluster") ? number(inc, "cluster", where, 0, 1) : 0.3f });
	}
	return out;
}

Json::Value Catalogue::write(const Entry &e) const
{
	const auto idOf = [](const Mineral &m) { return m.id; };
	Json::Value out;
	out["id"] = e.id;
	out["name"] = e.name;
	out["rock"] = e.rock;
	out["matrix"] = Json::objectValue;
	for (const Material::Part &p : e.material.matrix)
		out["matrix"][idOf(p.mineral)] = p.share;
	out["grain"] = e.material.grain;
	out["fabric"] = name(e.material.fabric);
	out["inclusions"] = Json::arrayValue;
	for (const Material::Inclusion &i : e.material.inclusions) {
		Json::Value v;
		v["mineral"] = idOf(i.mineral);
		v["share"] = i.share;
		v["size"] = i.size;
		v["habit"] = name(i.habit);
		v["cluster"] = i.cluster;
		out["inclusions"].append(v);
	}
	return out;
}

const Catalogue::Entry *Catalogue::find(const std::string &id) const
{
	for (const Entry &e : entries_)
		if (e.id == id)
			return &e;
	return nullptr;
}

std::optional<Mineral> Catalogue::mineral(const std::string &substance) const
{
	for (size_t i = 0; i < mineral_ids_.size(); i++)
		if (mineral_ids_[i] == substance)
			return minerals_[i];
	return std::nullopt;
}

Style styleOf(const Json::Value &json)
{
	Style s;
	for (const auto &[key, field] : STYLE)
		if (json.isMember(key))
			s.*field = number(json, key, "style", 0, 16);
	return s;
}

Json::Value write(const Style &s)
{
	Json::Value out;
	for (const auto &[key, field] : STYLE)
		out[key] = s.*field;
	return out;
}

namespace {

void bad(const err::Entry &entry, const std::string &why)
{
	err::fail(entry, { .detail = why });
}

Json::Value readFile(const std::string &path)
{
	std::ifstream in(path);
	if (!in)
		bad(errors::BadTable, "can't read " + path);
	Json::Value v;
	std::string errors;
	if (!Json::parseFromStream(Json::CharReaderBuilder(), in, &v, &errors))
		bad(errors::BadTable, path + " isn't JSON: " + errors);
	return v;
}

float number(const Json::Value &v, const char *field, const std::string &where, float lo, float hi)
{
	if (!v[field].isNumeric())
		bad(errors::BadMaterial, where + ": needs a number \"" + field + "\"");
	const float x = v[field].asFloat();
	if (x < lo || x > hi)
		bad(errors::BadMaterial, where + ": \"" + field + "\" is " + std::to_string(x) + ", outside "
				+ std::to_string(lo) + ".." + std::to_string(hi));
	return x;
}

std::map<std::string, Mineral> looksOf(const matter::Matter &m, const Json::Value &looks)
{
	std::map<std::string, Mineral> out;
	for (const std::string &id : looks["looks"].getMemberNames()) {
		const std::string where = "looks.json " + id;
		const Json::Value &l = looks["looks"][id];
		const auto s = std::find_if(m.substances().begin(), m.substances().end(),
				[&](const matter::Substance &x) { return x.id == id; });
		if (s == m.substances().end())
			bad(errors::BadTable, where + ": no such substance");
		const std::optional<Lustre> lustre = lustreOf(l["lustre"].asString());
		const std::optional<Habit> habit = habitOf(l["habit"].asString());
		if (!lustre || !habit)
			bad(errors::BadTable, where + ": an unknown lustre or habit");
		out[id] = { .id = id, .colour = s->colour, .density = (float)s->density_solid, .tint = (float)s->tint,
			.lustre = *lustre, .clarity = number(l, "clarity", where, 0, 1), .vary = number(l, "vary", where, 0, 1),
			.habit = *habit, .relief = number(l, "relief", where, 0, 1) };
	}
	return out;
}

} // namespace

} // namespace look
