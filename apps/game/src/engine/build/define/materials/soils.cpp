// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/materials/soils.h"
#include "src/engine/build/define/registry.h"
#include "src/engine/build/make/biomes.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/engine.h"
#include "src/engine/platform/base/exceptions.h"
#include "library/universe/matter/look/look.h"
#include "library/universe/matter/look/errors.gen.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "library/platform/error/error.h"
#include <json/json.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>

namespace soils {

namespace {

using terragen::Rock;

// How strongly a little dark matter stains a soil's colour (look::colour's power): humus browns a topsoil without
// hiding the rock it came from
constexpr float TINT = 0.5f;

double toDouble(terragen::fix v) { return (double)v / terragen::ONE; }

// What a point of a soil is made of: { substance or rock: share of its solid }
std::map<std::string, double> makeup(Rock rock, int stony, uint8_t point);
// Its fine earth alone (no stones, which are drawn as pebbles), as look paints it
look::Material fineEarth(const look::Catalogue &catalogue, Rock rock, uint8_t point);

std::string id(Rock rock, int stony)
{
	return std::string("soil_") + terragen::ROCK_NAMES[(int)rock] + (stony ? std::string("_") + terragen::SOIL_STONY_NAMES[stony] : "");
}
std::string texture(Rock rock, const char *what)
{
	return std::string("tf_soil_") + terragen::ROCK_NAMES[(int)rock] + what + ".png";
}
std::string pebbles(Rock rock, int stony)
{
	return std::string("tf_soil_") + terragen::ROCK_NAMES[(int)rock] + "_" + terragen::SOIL_STONY_NAMES[stony] + ".png";
}
// The rocks a soil is named by: each with something to weather (soilRock), once
template <class F> void eachRock(F f)
{
	for (int r = 0; r < (int)Rock::Count; r++)
		if (terragen::soilRock((Rock)r) == (Rock)r)
			f((Rock)r);
}
// The point painted as the texture, every other coloured against it by the palette (a palette only darkens,
// so it's the lightest)
uint8_t lightest(const look::Catalogue &catalogue, Rock rock);
Json::Value worldAligned(const std::string &name);
// A soil under a cover: the soil with the cover drawn over its top and down its sides; dug, it gives the soil (the
// cover's lost: TEMP(2026-12-22) until breaking is tool × material, turf cut by a spade); roots that bind hold it
// on its slope
Json::Value covered(Json::Value soil, Rock rock, int stony, const std::string &cover, const Json::Value &def);
void write(const std::string &path, const std::string &bytes);

} // namespace

void registerBlocks(engine::World &world)
{
	Json::Value soils;
	std::istringstream in(worldData(world.share, "soils.json"));
	std::string errors;
	if (!Json::parseFromStream(Json::CharReaderBuilder(), in, &soils, &errors))
		throw BaseException("world: soils.json isn't JSON: " + errors);
	// what grows on them: each cover a biome names (covers.json says what it is)
	const std::vector<std::string> covers = biomeCovers();
	Json::Value coverDefs;
	{
		std::ifstream f(world.share + "/matter/covers.json");
		if (!f || !Json::parseFromStream(Json::CharReaderBuilder(), f, &coverDefs, &errors))
			throw BaseException("world: matter/covers.json can't be read: " + errors);
		coverDefs = coverDefs["covers"];
		for (const std::string &cover : covers)
			if (!coverDefs.isMember(cover))
				throw BaseException("world: biomes.json names the cover \"" + cover + "\", which covers.json hasn't");
	}
	eachRock([&](Rock rock) {
		const std::string rockName = terragen::ROCK_NAMES[(int)rock];
		std::string rockTitle = rockName;
		rockTitle[0] = (char)std::toupper((unsigned char)rockTitle[0]);
		for (int stony = 0; stony < terragen::SOIL_STONY; stony++) {
			const std::string stonyName = terragen::SOIL_STONY_NAMES[stony];
			const Json::Value &s = soils["stony"][stonyName];
			if (!s.isObject())
				throw BaseException("world: soils.json has no stony class \"" + stonyName + "\"");
			const double stones = toDouble(terragen::soilStonesOf(stony));
			Json::Value points(Json::arrayValue), holds(Json::arrayValue);
			for (int32_t i = 0; i < terragen::SOIL_POINTS; i++) {
				const terragen::Soil pt = terragen::soilPoint((uint8_t)i);
				// what its pores hold where the ground's wet: its fine earth's water at field capacity (Saxton and
				// Rawls, simplified), clay and organic matter holding most, sand least, stones none, of the 45% of
				// it that's pores
				const double fc = std::min(0.45, 0.08 + 0.40 * toDouble(pt.clay) + 0.20 * toDouble(pt.silt) + 0.5 * toDouble(pt.organic));
				holds.append(std::min(1.0, fc * (1 - stones) / 0.45));
				Json::Value parts(Json::objectValue);
				for (const auto &[part, share] : makeup(rock, stony, (uint8_t)i))
					parts[part] = share;
				points.append(parts);
			}
			Json::Value groups = soils["groups"];
			for (const std::string &g : s["groups"].getMemberNames())
				groups[g] = s["groups"][g];
			groups["creative_materials"] = 1;
			Json::Value def;
			def["description"] = stony == terragen::SOIL_STONY - 1 ? rockTitle + " gravel"
					: s["prefix"].asString() + (s["prefix"].asString().empty() ? rockTitle : rockName) + " soil";
			def["tiles"].append(worldAligned(texture(rock, "")));
			def["paramtype2"] = "color";
			def["palette"] = texture(rock, "_palette");
			def["groups"] = groups;
			// grains with air (and water) between them
			def["_family"]["share"] = soils["share"];
			def["_family"]["points"] = points;
			def["_family"]["holds"] = holds;
			if (stony > 0) {
				// its stones: the rock itself, as pebbles (as they are, not the palette's colour)
				Json::Value overlay = worldAligned(pebbles(rock, stony));
				overlay["color"] = "white";
				def["overlay_tiles"].append(overlay);
			}
			addBlock(world, "core:" + id(rock, stony), def);
			for (const std::string &cover : covers)
				addBlock(world, "core:" + id(rock, stony) + "_" + cover, covered(def, rock, stony, cover, coverDefs[cover]));
		}
	});
	// every rock's soil by name, the generator's way (one with nothing to weather is granite's), and the old
	// four classes' (worlds from before sprint 194) as the rock each stood for
	for (int r = 0; r < (int)Rock::Count; r++)
		for (int stony = 0; stony < terragen::SOIL_STONY; stony++) {
			const std::string own = "core:" + id(terragen::soilRock((Rock)r), stony);
			world.items.get()->registerAlias("mapgen_" + id((Rock)r, stony), own);
			for (const std::string &cover : covers)
				world.items.get()->registerAlias("mapgen_" + id((Rock)r, stony) + "_" + cover, own + "_" + cover);
		}
	for (const auto &[old, rock] : { std::pair{ "granitic", Rock::Granite }, std::pair{ "basaltic", Rock::Basalt },
			std::pair{ "limy", Rock::Limestone }, std::pair{ "shaly", Rock::Shale } })
		for (int stony = 0; stony < terragen::SOIL_STONY; stony++) {
			const std::string was = std::string("soil_") + old + (stony ? std::string("_") + terragen::SOIL_STONY_NAMES[stony] : "");
			world.items.get()->registerAlias("core:" + was, "core:" + id(rock, stony));
			world.items.get()->registerAlias("tf_world:" + was, "core:" + id(rock, stony));
		}
	// the column's soil, as biomes name it: the generator puts the kind it is in its place
	for (const char *name : { "core:soil", "tf_world:soil", "mapgen_soil" })
		world.items.get()->registerAlias(name, "core:" + id(Rock::Granite, 0));
}

void bake(const look::Catalogue &catalogue, const std::string &dir)
{
	constexpr uint32_t SEED = 1;
	const look::Style &style = catalogue.style();
	eachRock([&](Rock rock) {
		const uint8_t ref = lightest(catalogue, rock);
		write(dir + "/" + texture(rock, ""), look::png(look::block(fineEarth(catalogue, rock, ref), style, SEED)));
		// the palette: each point's colour against the texture's (a channel it'd brighten stays as it is)
		const uint32_t base = look::colour(fineEarth(catalogue, rock, ref), TINT);
		look::Tile palette{ .size = 16, .rgba = std::vector<uint8_t>(16 * 16 * 4, 255) };
		for (int i = 0; i < terragen::SOIL_POINTS; i++) {
			const uint32_t c = look::colour(fineEarth(catalogue, rock, (uint8_t)i), TINT);
			for (int ch = 0; ch < 3; ch++) {
				const int shift = 16 - 8 * ch;
				const double was = std::max(1u, base >> shift & 255), is = c >> shift & 255;
				palette.rgba[(size_t)i * 4 + ch] = (uint8_t)std::lround(std::min(1.0, is / was) * 255);
			}
		}
		write(dir + "/" + texture(rock, "_palette"), look::png(palette));
		const look::Catalogue::Entry *stone = catalogue.find(terragen::ROCK_NAMES[(int)rock]);
		if (!stone)
			err::fail(look::errors::BadTable, { .detail = std::string("no blend for the rock ") + terragen::ROCK_NAMES[(int)rock] });
		for (int stony = 1; stony < terragen::SOIL_STONY; stony++)
			write(dir + "/" + pebbles(rock, stony),
					look::png(look::pebbles(stone->material, (float)toDouble(terragen::soilStonesOf(stony)), style, SEED + stony)));
	});
}

namespace {

std::map<std::string, double> makeup(Rock rock, int stony, uint8_t point)
{
	const terragen::Soil pt = terragen::soilPoint(point);
	const terragen::SoilMinerals minerals = terragen::soilMinerals(rock);
	const double organic = toDouble(pt.organic), mineral = 1 - organic, stones = toDouble(terragen::soilStonesOf(stony));
	const double fine = mineral * (1 - stones);
	std::map<std::string, double> out;
	const auto add = [&](const std::string &id, double share) {
		if (share > 0)
			out[id] += share;
	};
	add(terragen::ROCK_NAMES[(int)rock], mineral * stones);
	for (const terragen::SoilMinerals::Part &p : minerals.grains)
		add(p.id, fine * toDouble(pt.sand + pt.silt) * toDouble(p.share));
	for (const terragen::SoilMinerals::Part &p : minerals.clay)
		add(p.id, fine * toDouble(pt.clay) * toDouble(p.share));
	add("humus", organic);
	return out;
}

look::Material fineEarth(const look::Catalogue &catalogue, Rock rock, uint8_t point)
{
	look::Material m{ .grain = 0.3f, .fabric = look::Fabric::Loose };
	for (const auto &[part, share] : makeup(rock, 0, point)) {
		if (part == terragen::ROCK_NAMES[(int)rock])
			continue; // its stones: drawn as pebbles
		const std::optional<look::Mineral> min = catalogue.mineral(part);
		if (!min)
			err::fail(look::errors::BadTable, { .detail = "soil_" + std::string(terragen::ROCK_NAMES[(int)rock]) + ": " + part + " has no look in looks.json" });
		m.matrix.push_back({ *min, (float)share });
	}
	return m;
}

uint8_t lightest(const look::Catalogue &catalogue, Rock rock)
{
	uint8_t best = 0;
	double most = -1;
	for (int i = 0; i < terragen::SOIL_POINTS; i++) {
		const uint32_t c = look::colour(fineEarth(catalogue, rock, (uint8_t)i), TINT);
		const double luma = 0.299 * (c >> 16 & 255) + 0.587 * (c >> 8 & 255) + 0.114 * (c & 255);
		if (luma > most) {
			most = luma;
			best = (uint8_t)i;
		}
	}
	return best;
}

Json::Value covered(Json::Value soil, Rock rock, int stony, const std::string &cover, const Json::Value &def)
{
	std::string under = soil["description"].asString();
	under[0] = (char)std::tolower((unsigned char)under[0]);
	soil["description"] = def["name"].asString() + " over " + under;
	Json::Value overlays(Json::arrayValue);
	Json::Value top = worldAligned(look::coverTexture(cover, look::Face::Top)), side = worldAligned(look::coverTexture(cover, look::Face::North));
	top["color"] = "white";
	side["color"] = "white";
	overlays.append(top);
	overlays.append(stony > 0 ? soil["overlay_tiles"][0] : Json::Value("")); // its bottom: its own stones, if any
	overlays.append(side);
	soil["overlay_tiles"] = overlays;
	soil["drop"] = "core:" + id(rock, stony);
	soil["groups"].removeMember("creative_materials");
	soil["groups"]["not_in_creative_inventory"] = 1;
	soil["groups"]["covered"] = 1;
	if (def.get("binds", false).asBool()) {
		soil["groups"].removeMember("loose");
		soil["groups"].removeMember("pile_repose");
	}
	return soil;
}

Json::Value worldAligned(const std::string &name)
{
	Json::Value tile;
	tile["name"] = name;
	tile["align_style"] = "world";
	tile["scale"] = look::SPAN;
	return tile;
}

void write(const std::string &path, const std::string &bytes)
{
	std::ofstream f(path, std::ios::binary);
	f << bytes;
	if (!f)
		err::fail(look::errors::CantWrite, { .detail = path });
}

} // namespace

} // namespace soils
