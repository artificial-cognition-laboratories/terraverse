// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/creatures/specimen.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <stdexcept>

namespace creatures::specimen {

const CoatPart COAT_PARTS[5] = {
	{ "back", &fauna::Coat::back },
	{ "belly", &fauna::Coat::belly },
	{ "legs", &fauna::Coat::legs },
	{ "face", &fauna::Coat::face },
	{ "feet", &fauna::Coat::feet },
};

namespace {
const fauna::PlanRow &planNamed(const std::string &id);
} // namespace

Json::Value json(const Specimen &s)
{
	const fauna::PlanRow &row = fauna::row(s.creature.plan);
	Json::Value out;
	out["plan"] = row.id;
	out["preset"] = s.preset;
	Json::Value &genes = out["genes"] = Json::Value(Json::objectValue);
	for (size_t i = 0; i < row.genes.size(); i++)
		genes[row.genes[i].id] = s.creature.genes[i];
	Json::Value &coat = out["coat"] = Json::Value(Json::objectValue);
	for (const CoatPart &part : COAT_PARTS)
		coat[part.id] = hex(s.creature.coat.*part.colour);
	out["individual"] = s.individual;
	if (!s.temper.empty())
		out["temper"] = s.temper;
	return out;
}

Specimen read(const Json::Value &json)
{
	if (!json.isObject() || !json["plan"].isString() || !json["preset"].isString() || !json["genes"].isObject() ||
			!json["coat"].isObject() || !json["individual"].isUInt())
		throw std::runtime_error("a specimen is { plan, preset, genes, coat, individual }");
	Specimen s;
	const fauna::PlanRow &row = planNamed(json["plan"].asString());
	s.preset = json["preset"].asString();
	const auto preset = std::find_if(row.presets.begin(), row.presets.end(), [&](const fauna::Preset &p) { return s.preset == p.name; });
	if (preset == row.presets.end())
		throw std::runtime_error("a " + std::string(row.id) + " has no preset \"" + s.preset + "\"");
	s.individual = json["individual"].asUInt();
	if (json["temper"].isString())
		s.temper = json["temper"].asString();
	s.creature.plan = row.plan;
	// A gene the plan gained after the species was kept takes its preset's: a world keeps the mods it was made
	// with, so its creatures predate genes added since (horns, sprint 182). One that's there but not a number is wrong.
	for (size_t i = 0; i < row.genes.size(); i++) {
		const Json::Value &v = json["genes"][row.genes[i].id];
		if (!v.isNull() && !v.isNumeric())
			throw std::runtime_error(std::string("the gene ") + row.genes[i].id + " isn't a number");
		s.creature.genes.push_back(v.isNull() ? preset->creature.genes[i] : v.asFloat());
	}
	for (const CoatPart &part : COAT_PARTS) {
		const Json::Value &v = json["coat"][part.id];
		if (!v.isString())
			throw std::runtime_error(std::string("the coat's ") + part.id + " is missing");
		s.creature.coat.*part.colour = rgb(v.asString());
	}
	try {
		fauna::rig(s.creature); // (its genes in their ranges)
	} catch (const std::invalid_argument &e) {
		throw std::runtime_error(e.what());
	}
	return s;
}

std::string line(const Specimen &s)
{
	Json::StreamWriterBuilder w;
	w["indentation"] = "";
	return Json::writeString(w, json(s));
}

Specimen fromLine(const std::string &text)
{
	Json::Value v;
	Json::CharReaderBuilder r;
	std::string errors;
	std::istringstream in(text);
	if (!Json::parseFromStream(r, in, &v, &errors))
		throw std::runtime_error("a creature isn't JSON: " + errors);
	return read(v);
}

uint64_t hash(const Specimen &s)
{
	uint64_t h = 1469598103934665603ull;
	const auto mix = [&](const void *data, size_t n) {
		const auto *bytes = static_cast<const unsigned char *>(data);
		for (size_t i = 0; i < n; i++)
			h = (h ^ bytes[i]) * 1099511628211ull;
	};
	mix(&s.creature.plan, sizeof(s.creature.plan));
	for (float g : s.creature.genes)
		mix(&g, sizeof(g));
	for (const CoatPart &part : COAT_PARTS)
		mix(&(s.creature.coat.*part.colour), sizeof(uint32_t));
	mix(&s.individual, sizeof(s.individual));
	return h;
}

fauna::Creature creature(const Specimen &s)
{
	return fauna::individual(s.creature, s.individual);
}

std::string hex(uint32_t rgb)
{
	char out[8];
	std::snprintf(out, sizeof(out), "#%06x", rgb & 0xffffff);
	return out;
}

uint32_t rgb(const std::string &hex)
{
	unsigned v = 0;
	char extra = 0;
	if (hex.size() != 7 || hex[0] != '#' || std::sscanf(hex.c_str() + 1, "%6x%c", &v, &extra) != 1)
		throw std::runtime_error("\"" + hex + "\" isn't a colour (#rrggbb)");
	return v;
}

namespace {
const fauna::PlanRow &planNamed(const std::string &id)
{
	for (const fauna::PlanRow &row : fauna::plans())
		if (id == row.id)
			return row;
	throw std::runtime_error("no body plan \"" + id + "\"");
}
} // namespace

} // namespace creatures::specimen
