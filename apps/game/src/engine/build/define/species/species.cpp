// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/species/species.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <sstream>
#include <stdexcept>

namespace species {

namespace {

using flora::fix;

double real(fix v) { return v / (double)flora::ONE; }
fix fixedIn(const Json::Value &json, const char *field, double lo, double hi);
uint32_t colourIn(const Json::Value &json, const char *field);
std::string hex(uint32_t rgb);

// a lineage's colours, by name
struct Named
{
	const char *name;
	uint32_t flora::Colours::*colour;
};
const Named COLOURS[] = { { "bark", &flora::Colours::bark }, { "leaf", &flora::Colours::leaf }, { "vein", &flora::Colours::vein },
	{ "bloom", &flora::Colours::bloom }, { "autumn", &flora::Colours::autumn }, { "fruit", &flora::Colours::fruit } };

} // namespace

Json::Value json(const flora::Lineage &l)
{
	Json::Value out;
	out["kind"] = flora::presets().at((size_t)l.preset).id;
	out["name"] = l.name;
	out["seed"] = (Json::UInt)l.seed;
	for (int g = 0; g < (int)flora::Gene::Count; g++)
		out["genes"][flora::GENES[g].id] = real(l.genes[g]);
	out["cover"]["on"] = l.cover.on;
	out["cover"]["tufted"] = real(l.cover.tufted);
	out["cover"]["flowers"] = real(l.cover.flowers);
	out["cold"] = real(l.cold);
	out["dry"] = real(l.dry);
	out["shade"] = real(l.shade);
	out["sodden"] = real(l.sodden);
	out["stores"] = l.stores;
	out["evergreen"] = l.evergreen;
	out["wetFeet"] = l.wet_feet;
	for (const Named &c : COLOURS)
		out["colours"][c.name] = hex(l.colours.*c.colour);
	return out;
}

flora::Lineage lineage(const Json::Value &in)
{
	if (!in.isObject())
		throw std::invalid_argument("a lineage is an object");
	flora::Lineage l{};
	l.preset = -1;
	// (`preset`: as the lab wrote it before sprint 176)
	const std::string kind = in.isMember("kind") ? in["kind"].asString() : in["preset"].asString();
	for (int p = 0; p < (int)flora::presets().size(); p++)
		if (kind == flora::presets()[(size_t)p].id)
			l.preset = p;
	if (l.preset < 0)
		throw std::invalid_argument("no kind \"" + kind + "\"");
	if (!in["name"].isString() || !in["seed"].isUInt())
		throw std::invalid_argument("a lineage has a name and a seed (a whole number)");
	l.name = in["name"].asString();
	l.seed = in["seed"].asUInt();
	if (!in["genes"].isObject())
		throw std::invalid_argument("a lineage has its genes, { id: value }");
	for (const std::string &id : in["genes"].getMemberNames()) {
		bool known = false;
		for (int g = 0; g < (int)flora::Gene::Count; g++)
			known = known || id == flora::GENES[g].id;
		if (!known)
			throw std::invalid_argument("no gene \"" + id + "\"");
	}
	for (int g = 0; g < (int)flora::Gene::Count; g++) {
		const flora::GeneInfo &info = flora::GENES[g];
		l.genes[(size_t)g] = in["genes"].isMember(info.id) ? fixedIn(in["genes"], info.id, real(info.lo), real(info.hi)) : info.usual;
		if (info.whole)
			l.genes[(size_t)g] = terragen::toFix(terragen::roundInt(l.genes[(size_t)g]));
	}
	const Json::Value &cover = in["cover"];
	if (!cover.isObject() || !cover["on"].isBool())
		throw std::invalid_argument("a lineage has its cover, { on, tufted, flowers }");
	l.cover.on = cover["on"].asBool();
	l.cover.tufted = fixedIn(cover, "tufted", 0, 1);
	l.cover.flowers = fixedIn(cover, "flowers", 0, 1);
	l.cold = fixedIn(in, "cold", 0, 1);
	l.dry = fixedIn(in, "dry", 0, 1);
	l.shade = fixedIn(in, "shade", 0, 1);
	l.sodden = fixedIn(in, "sodden", 0, 2);
	if (!in["stores"].isBool() || !in["evergreen"].isBool() || !in["wetFeet"].isBool())
		throw std::invalid_argument("a lineage says whether it stores water, is evergreen, and needs wet feet");
	l.stores = in["stores"].asBool();
	l.evergreen = in["evergreen"].asBool();
	l.wet_feet = in["wetFeet"].asBool();
	if (!in["colours"].isObject())
		throw std::invalid_argument("a lineage has its colours");
	for (const Named &c : COLOURS)
		l.colours.*c.colour = colourIn(in["colours"], c.name);
	// (where it lives is its world's: flora::homed)
	l.home = { flora::ONE, 0, 0 };
	l.range = flora::ONE;
	return l;
}

flora::Species read(const std::string &id, const Json::Value &json)
{
	flora::Species s;
	s.id = id;
	try {
		if (json.isMember("family") && (!json["family"].isString() || json["family"].asString().empty()))
			throw std::invalid_argument("its family is a name");
		s.family = json.isMember("family") ? json["family"].asString() : "";
		s.lineage = lineage(json);
	} catch (const std::invalid_argument &e) {
		throw std::invalid_argument("species " + id + ": " + e.what());
	}
	flora::check(s);
	return s;
}

std::string text(const flora::Table &table)
{
	Json::Value out(Json::arrayValue);
	for (const std::optional<flora::Species> &s : table) {
		if (!s) {
			out.append(Json::Value());
			continue;
		}
		Json::Value one;
		one["id"] = s->id;
		one["lineage"] = json(s->lineage);
		if (!s->family.empty())
			one["lineage"]["family"] = s->family;
		out.append(one);
	}
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	return Json::writeString(writer, out);
}

flora::Table table(const std::string &text)
{
	Json::Value in;
	Json::CharReaderBuilder reader;
	std::string errors;
	std::istringstream stream(text);
	if (!Json::parseFromStream(reader, stream, &in, &errors) || !in.isArray())
		throw std::invalid_argument("a species table is a JSON array: " + errors);
	flora::Table out;
	for (const Json::Value &one : in) {
		if (one.isNull()) {
			out.emplace_back();
			continue;
		}
		if (!one["id"].isString())
			throw std::invalid_argument("a species in a table has its id");
		out.emplace_back(read(one["id"].asString(), one["lineage"]));
	}
	return out;
}

std::shared_ptr<const flora::Table> preview()
{
	static const std::shared_ptr<const flora::Table> table =
			std::make_shared<const flora::Table>(flora::tableOf(flora::lineages(flora::STARTER_SEED, flora::STARTER_COUNT), "flora"));
	return table;
}

flora::Table settle(const Slots &kept, std::vector<flora::Species> declared)
{
	flora::Table out(kept.size());
	std::vector<bool> placed(declared.size(), false);
	for (size_t slot = 0; slot < kept.size(); slot++)
		for (size_t d = 0; d < declared.size() && kept[slot]; d++)
			if (!placed[d] && declared[d].id == *kept[slot]) {
				out[slot] = std::move(declared[d]);
				placed[d] = true;
			}
	for (size_t d = 0; d < declared.size(); d++)
		if (!placed[d])
			out.emplace_back(std::move(declared[d]));
	if ((int)out.size() > flora::SPECIES_MOST)
		throw std::invalid_argument("a world holds " + std::to_string(flora::SPECIES_MOST) + " plant species at most, gone ones counted; this one would hold " +
				std::to_string(out.size()));
	return out;
}

Slots slotsOf(const flora::Table &table)
{
	Slots out;
	for (const std::optional<flora::Species> &s : table)
		out.push_back(s ? std::optional<std::string>(s->id) : std::nullopt);
	return out;
}

std::string slotsText(const Slots &slots)
{
	Json::Value out;
	out["slots"] = Json::Value(Json::arrayValue);
	for (const std::optional<std::string> &id : slots)
		out["slots"].append(id ? Json::Value(*id) : Json::Value());
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "\t";
	return Json::writeString(writer, out) + "\n";
}

Slots slots(const std::string &text)
{
	Json::Value in;
	Json::CharReaderBuilder reader;
	std::string errors;
	std::istringstream stream(text);
	if (!Json::parseFromStream(reader, stream, &in, &errors) || !in["slots"].isArray())
		throw std::invalid_argument("it isn't { \"slots\": [id | null] }: " + errors);
	Slots out;
	for (const Json::Value &id : in["slots"]) {
		if (!id.isNull() && !id.isString())
			throw std::invalid_argument("a slot is a species' id, or null");
		out.push_back(id.isNull() ? std::nullopt : std::optional<std::string>(id.asString()));
	}
	return out;
}

namespace {

fix fixedIn(const Json::Value &json, const char *field, double lo, double hi)
{
	if (!json[field].isNumeric())
		throw std::invalid_argument(std::string("'") + field + "' is a number");
	const double v = json[field].asDouble();
	if (!(v >= lo - 1e-9 && v <= hi + 1e-9))
		throw std::invalid_argument(std::string("'") + field + "' is out of range (" + std::to_string(lo) + " to " + std::to_string(hi) + ")");
	return (fix)std::llround(std::clamp(v, lo, hi) * flora::ONE);
}

uint32_t colourIn(const Json::Value &json, const char *field)
{
	const std::string text = json[field].isString() ? json[field].asString() : "";
	if (text.size() != 7 || text[0] != '#' || text.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos)
		throw std::invalid_argument(std::string("colour '") + field + "' is #rrggbb");
	return (uint32_t)std::stoul(text.substr(1), nullptr, 16);
}

std::string hex(uint32_t rgb)
{
	char out[8];
	std::snprintf(out, sizeof(out), "#%06x", rgb & 0xffffff);
	return out;
}

} // namespace

} // namespace species
