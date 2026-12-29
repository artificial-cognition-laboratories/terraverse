// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/crops/crops.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/runtime/state/environment/environment.h"
#include "src/engine/platform/system/porting.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace crops {

namespace {

const float MINUTES = 1440; // a day's

const Json::Value &need(const Json::Value &v, const char *field, const std::string &where);

} // namespace

Crops Crops::boot(const Json::Value &table)
{
	Crops c;
	const Json::Value &plants = need(table, "plants", "crops.json");
	if (!plants.isArray() || plants.empty())
		throw std::invalid_argument("plants is a list of plants");
	if (plants.size() > 255)
		throw std::invalid_argument("plants: 255 at most (a spot holds one in a byte)");
	for (const Json::Value &p : plants) {
		Plant plant;
		plant.id = need(p, "id", "a plant").asString();
		plant.name = need(p, "name", plant.id).asString();
		plant.seed = p.get("seed", "").asString();
		plant.width = p.get("width", 0.5).asFloat();
		plant.wild = nicheOf(p.get("wild", Json::Value()), plant.id);
		if (!(plant.width > 0 && plant.width <= 1.5f))
			throw std::invalid_argument(plant.id + ": width is blocks across, over 0 and 1.5 at most");
		for (const Json::Value &s : need(p, "stages", plant.id)) {
			Stage stage{ need(s, "node", plant.id + "'s stage").asString(), (u8)need(s, "height", plant.id + "'s stage").asUInt(),
				s.get("across", 0).asFloat(), s.get("days", 0).asFloat() };
			if (stage.across < 0 || stage.across > 1)
				throw std::invalid_argument(plant.id + ": a stage's drawn 0..1 blocks across");
			if (stage.height == 0 || stage.height > 48)
				throw std::invalid_argument(plant.id + ": a stage's height is 1..48 sixteenths");
			if (stage.days < 0)
				throw std::invalid_argument(plant.id + ": a stage's days are 0 or more");
			for (const Json::Value &v : s.get("variants", Json::arrayValue))
				stage.variants.push_back(v.asString());
			plant.stages.push_back(stage);
		}
		if (plant.stages.empty())
			throw std::invalid_argument(plant.id + " has no stages");
		for (const Json::Value &d : p.get("drops", Json::arrayValue))
			plant.drops.push_back({ need(d, "item", plant.id + "'s drop").asString(), (u16)d.get("count", 1).asUInt(),
				d.get("chance", 1.0).asFloat(), d.get("ripe", false).asBool() });
		for (const Plant &other : c.m_plants)
			if (other.id == plant.id || (!plant.seed.empty() && other.seed == plant.seed))
				throw std::invalid_argument(plant.id + ": its id, or its seed, is another plant's too");
		if (p.isMember("sward")) {
			const Json::Value &sw = p["sward"];
			const std::string family = need(sw, "family", plant.id).asString();
			plant.stature = need(sw, "stature", plant.id).asInt();
			if (plant.stature < 0 || plant.stature > 2)
				throw std::invalid_argument(plant.id + ": a sward's stature is 0 (short), 1 or 2 (tall)");
			const auto at = std::find(c.m_families.begin(), c.m_families.end(), family);
			plant.family = (int)(at - c.m_families.begin());
			if (at == c.m_families.end()) {
				c.m_families.push_back(family);
				c.m_statures.push_back({ 0, 0, 0 });
			}
			c.m_statures[plant.family][plant.stature] = (u8)(c.m_plants.size() + 1);
		}
		c.m_plants.push_back(std::move(plant));
	}
	return c;
}

Json::Value Crops::shipped()
{
	const std::string path = porting::path_share + DIR_DELIM "world" DIR_DELIM "crops.json";
	std::ifstream in(path, std::ios::binary);
	if (!in)
		throw std::invalid_argument(path + " is missing");
	Json::Value v;
	std::string errors;
	Json::CharReaderBuilder b;
	if (!Json::parseFromStream(b, in, &v, &errors))
		throw std::invalid_argument(path + ": " + errors);
	return v;
}

const Plant *Crops::of(const plot::Spot &s) const
{
	return s.plant == 0 || s.plant > m_plants.size() ? nullptr : &m_plants[s.plant - 1];
}

std::optional<u8> Crops::byId(const std::string &id) const
{
	for (size_t i = 0; i < m_plants.size(); i++)
		if (m_plants[i].id == id)
			return (u8)(i + 1);
	return std::nullopt;
}

std::optional<u8> Crops::sownBy(const std::string &item) const
{
	for (size_t i = 0; i < m_plants.size(); i++)
		if (!m_plants[i].seed.empty() && m_plants[i].seed == item)
			return (u8)(i + 1);
	return std::nullopt;
}

u32 Crops::now(Environment &env)
{
	return env.getDayCount() * (u32)MINUTES + (u32)(env.getTimeOfDayF() * MINUTES);
}

int Crops::stage(const plot::Spot &s, u32 now) const
{
	const Plant *p = of(s);
	if (!p)
		return 0;
	const int last = (int)p->stages.size() - 1;
	if (s.sown == plot::WILD)
		return last;
	float age = now > s.sown ? (float)(now - s.sown) : 0;
	for (int i = 0; i < last; i++) {
		age -= p->stages[i].days * MINUTES;
		if (age < 0)
			return i;
	}
	return last;
}

bool Crops::ripe(const plot::Spot &s, u32 now) const
{
	const Plant *p = of(s);
	return p && stage(s, now) == (int)p->stages.size() - 1;
}

std::optional<u32> Crops::next(const plot::Spot &s, u32 now) const
{
	const Plant *p = of(s);
	if (!p || s.sown == plot::WILD)
		return std::nullopt;
	float at = (float)s.sown;
	for (size_t i = 0; i + 1 < p->stages.size(); i++) {
		at += p->stages[i].days * MINUTES;
		if (at > (float)now)
			return (u32)std::ceil(at);
	}
	return std::nullopt;
}

namespace {

const Json::Value &need(const Json::Value &v, const char *field, const std::string &where)
{
	if (!v.isObject() || !v.isMember(field))
		throw std::invalid_argument(where + " has no " + field);
	return v[field];
}

} // namespace

} // namespace crops
