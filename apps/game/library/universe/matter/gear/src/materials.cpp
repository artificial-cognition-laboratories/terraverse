// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/gear/gear.h"
#include "library/universe/matter/gear/errors.gen.h"
#include "library/universe/matter/matter/matter.h"
#include "library/platform/error/error.h"
#include <json/json.h>
#include <algorithm>
#include <fstream>

// The table read once, each material's density from what it is
namespace gear {

namespace {

// What a material is, in bulk: kg/m³, and W/(m·K) where the table of matter knows it.
struct Bulk
{
	double density;
	std::optional<double> conducts;
};

[[noreturn]] void bad(const std::string &why);
Json::Value readFile(const std::string &path);
Material read(const Json::Value &v, const matter::Matter &m);
std::optional<Bulk> bulkOf(const std::string &id, const matter::Matter &m);
// A number over 0; `otherwise` where it's left out (none: it must be there).
float number(const Json::Value &v, const char *field, const std::string &where, std::optional<float> otherwise = std::nullopt);

} // namespace

Materials Materials::load(const std::string &dir)
{
	std::optional<matter::Matter> m;
	try {
		m = matter::Matter::load(dir);
	} catch (const matter::MatterError &e) {
		bad(e.what());
	}
	const Json::Value table = readFile(dir + "/gear.json");
	std::vector<Material> all;
	for (const Json::Value &v : table["materials"]) {
		Material made = read(v, *m);
		if (std::any_of(all.begin(), all.end(), [&](const Material &o) { return o.id == made.id; }))
			bad(made.id + " is there twice");
		all.push_back(std::move(made));
	}
	Materials out(std::move(all));
	if (!out.find("steel"))
		bad("there's no steel, which every form's measured against");
	return out;
}

const Material *Materials::find(const std::string &id) const
{
	const auto it = std::find_if(m_all.begin(), m_all.end(), [&](const Material &m) { return m.id == id; });
	return it == m_all.end() ? nullptr : &*it;
}

namespace {

Material read(const Json::Value &v, const matter::Matter &m)
{
	Material out{ .id = v["id"].asString(), .name = v["name"].asString(), .of = v["of"].asString() };
	if (out.id.empty() || out.name.empty())
		bad("a material needs an id and a name");
	const auto group = std::find(GROUPS.begin(), GROUPS.end(), v["group"].asString());
	if (group == GROUPS.end())
		bad(out.id + ": no group \"" + v["group"].asString() + "\"");
	out.group = (Group)(group - GROUPS.begin());
	const std::optional<Bulk> bulk = bulkOf(out.of, m);
	if (!bulk)
		bad(out.id + ": it's of \"" + out.of + "\", which is neither a substance nor a blend");
	const float share = number(v, "share", out.id, 1);
	if (share > 1)
		bad(out.id + ": share is how much of it is matter, at most 1");
	out.density = (float)bulk->density * share;
	out.hardness = number(v, "hardness", out.id);
	out.strength = number(v, "strength", out.id);
	out.toughness = number(v, "toughness", out.id);
	// (a blend's isn't its parts' averaged: brass conducts a third of what either metal in it does. So it must say)
	out.conducts = number(v, "conducts", out.id, bulk->conducts);
	out.keen = number(v, "keen", out.id, 1);
	return out;
}

std::optional<Bulk> bulkOf(const std::string &id, const matter::Matter &m)
{
	for (const matter::Substance &s : m.substances())
		if (s.id == id)
			return Bulk{ s.density_solid, s.conducts(matter::State::Solid) };
	for (const matter::Blend &b : m.blends())
		if (b.id == id) {
			double volume = 0; // of a kilogram: its parts' volumes added up
			for (const matter::Blend::Part &p : b.parts)
				volume += p.share / m.substances()[p.substance].density_solid;
			return Bulk{ 1 / volume, std::nullopt };
		}
	return std::nullopt;
}

float number(const Json::Value &v, const char *field, const std::string &where, std::optional<float> otherwise)
{
	if (!v.isMember(field) && otherwise)
		return *otherwise;
	if (!v[field].isNumeric() || !(v[field].asFloat() > 0))
		bad(where + ": " + field + " is a number over 0");
	return v[field].asFloat();
}

Json::Value readFile(const std::string &path)
{
	std::ifstream in(path);
	Json::Value out;
	std::string errors;
	if (!in || !Json::parseFromStream(Json::CharReaderBuilder(), in, &out, &errors))
		bad(path + (in ? " isn't JSON: " + errors : " can't be read"));
	if (!out["materials"].isArray())
		bad(path + " needs \"materials\"");
	return out;
}

void bad(const std::string &why)
{
	err::fail(errors::BadTable, { .detail = why });
}

} // namespace

} // namespace gear
