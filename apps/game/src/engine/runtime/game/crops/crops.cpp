// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/crops/crops.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/runtime/state/environment/environment.h"
#include "src/engine/platform/system/porting.h"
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
		plant.wild = p.get("wild", 0).asFloat();
		if (plant.wild < 0)
			throw std::invalid_argument(plant.id + ": wild is a weight, 0 or more");
		if (!(plant.width > 0 && plant.width <= 1.5f))
			throw std::invalid_argument(plant.id + ": width is blocks across, over 0 and 1.5 at most");
		for (const Json::Value &s : need(p, "stages", plant.id)) {
			Stage stage{ need(s, "node", plant.id + "'s stage").asString(), (u8)need(s, "height", plant.id + "'s stage").asUInt(),
				s.get("days", 0).asFloat() };
			if (stage.height == 0 || stage.height > 48)
				throw std::invalid_argument(plant.id + ": a stage's height is 1..48 sixteenths");
			if (stage.days < 0)
				throw std::invalid_argument(plant.id + ": a stage's days are 0 or more");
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
		const u32 weight = (u32)std::lround(plant.wild * 100);
		c.m_plants.push_back(std::move(plant));
		if (weight > 0)
			c.m_wild.emplace_back((c.m_wild.empty() ? 0 : c.m_wild.back().first) + weight, (u8)c.m_plants.size());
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

std::optional<u8> Crops::wild(u32 roll) const
{
	if (m_wild.empty())
		return std::nullopt;
	const u32 at = roll % m_wild.back().first;
	for (const auto &[upto, plant] : m_wild)
		if (at < upto)
			return plant;
	return m_wild.back().second;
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
