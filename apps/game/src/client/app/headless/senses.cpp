// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/senses.h"
#include "src/client/app/headless/rig.h"
#include "src/engine/platform/base/exceptions.h"
#include <algorithm>

namespace headless {

namespace {

// Every sense there is: its name in a fit (its channel's), how it's declared, and how often it reads.
struct Known
{
	const char *name;
	Json::Value (*declared)();
	std::unique_ptr<Sense> (*made)();
	float rate; // a second; 0: as it comes
};
const std::vector<Known> &known();

} // namespace

Senses::Senses(Opts o)
{
	if (o.fit.senses)
		for (const auto &[name, asked] : *o.fit.senses) {
			bool is = name == "hearing"; // (Ears')
			for (const Known &k : known())
				is |= name == k.name;
			if (!is)
				throw BaseException("body: there's no sense called " + name);
		}
	for (const Known &k : known()) {
		Fit::Sense asked;
		if (o.fit.senses) {
			const auto it = o.fit.senses->find(k.name);
			if (it == o.fit.senses->end())
				continue;
			asked = it->second;
		}
		Has has{ .channel = std::string("/") + k.name, .declared = k.declared(), .sense = k.made(), .every = 0, .noise = asked.noise };
		if (asked.noise > 0) {
			if (has.declared["kind"] != "vector")
				throw BaseException(std::string("body: ") + k.name + " isn't numbers: it can't have noise");
			for (Json::Value &c : has.declared["components"])
				if (c["unit"] != "bool" && c["unit"] != "category")
					c["noise"] = asked.noise;
		}
		if (const float rate = asked.rate.value_or(k.rate); k.rate > 0) {
			has.declared["rate"] = rate;
			has.every = (unsigned long long)std::lround(1000 / rate);
		}
		m_has.push_back(std::move(has));
	}
}

Json::Value Senses::declared() const
{
	Json::Value list(Json::arrayValue);
	for (const Has &has : m_has)
		list.append(has.declared);
	return list;
}

bool Senses::has(const std::string &name) const
{
	return std::any_of(m_has.begin(), m_has.end(), [&](const Has &h) { return h.channel == "/" + name; });
}

std::vector<Json::Value> Senses::read(unsigned long long now, const Moment &moment)
{
	std::vector<Json::Value> out;
	for (Has &has : m_has) {
		has.sense->step(moment);
		if (now < has.next)
			continue;
		std::vector<Json::Value> readings = has.sense->read(moment);
		if (!readings.empty())
			has.next = std::max(has.next + has.every, now); // (by its own clock: a step a little early or late costs none)
		for (Json::Value &r : readings) {
			if (has.noise > 0) {
				std::normal_distribution<float> off(0, has.noise);
				for (Json::ArrayIndex i = 0; i < r["v"].size(); i++)
					if (const Json::Value &unit = has.declared["components"][i]["unit"]; unit != "bool" && unit != "category")
						r["v"][i] = r["v"][i].asFloat() + off(m_dice);
			}
			r["ch"] = has.channel;
			r["at"] = Json::UInt64(now);
			out.push_back(std::move(r));
		}
	}
	return out;
}

namespace {

struct Component
{
	const char *name, *unit;
};

Json::Value vector(const char *channel, const char *frame, const char *profile, std::initializer_list<Component> components)
{
	Json::Value sense;
	sense["channel"] = channel;
	sense["kind"] = "vector";
	if (frame)
		sense["frame"] = frame;
	sense["profile"] = profile;
	for (const Component &c : components) {
		Json::Value item;
		item["name"] = c.name;
		item["unit"] = c.unit;
		sense["components"].append(item);
	}
	return sense;
}

Json::Value text(const char *channel, const std::string &describes)
{
	Json::Value sense;
	sense["channel"] = channel;
	sense["kind"] = "text";
	sense["format"] = "json";
	sense["schema"]["type"] = "object";
	sense["schema"]["description"] = describes;
	return sense;
}

Json::Value imuSaid()
{
	return vector("/imu", "head", "sensor_msgs/Imu", { { "accel.x", "m/s²" }, { "accel.y", "m/s²" }, { "accel.z", "m/s²" },
		{ "gyro.x", "rad/s" }, { "gyro.y", "rad/s" }, { "gyro.z", "rad/s" } });
}
Json::Value contactSaid() { return vector("/contact", "base", "axon/contact", { { "ground", "bool" }, { "climbing", "bool" }, { "submerged", "bool" } }); }
Json::Value interoceptionSaid()
{
	return vector("/interoception", nullptr, "axon/interoception", { { "health", "fraction" }, { "breath", "fraction" }, { "dead", "bool" } });
}
Json::Value positionSaid()
{
	return vector("/position", "world", "axon/position", { { "x", "m" }, { "y", "m" }, { "z", "m" }, { "yaw", "rad" }, { "pitch", "rad" } });
}
Json::Value blocksSaid()
{
	Json::Value blocks = text("/blocks", "The blocks within " + std::to_string(senses::BLOCKS_REACH) + " of the body that aren't air: "
		"`at` is the body's own node, in the world place (m); each block [dx, dy, dz, name] from it");
	blocks["frame"] = "world";
	blocks["profile"] = "terraverse/blocks";
	return blocks;
}
Json::Value chatSaid() { return text("/chat", "A line said in the world: { from, text }; from is empty for the server's own"); }

Json::Value touchSaid()
{
	return vector("/touch", "base", "axon/touch", { { "feet", "bool" }, { "head", "bool" }, { "legs.front", "bool" }, { "legs.back", "bool" }, { "legs.left", "bool" },
		{ "legs.right", "bool" }, { "trunk.front", "bool" }, { "trunk.back", "bool" }, { "trunk.left", "bool" }, { "trunk.right", "bool" } });
}
Json::Value jointSpeedsSaid()
{
	Json::Value s = rig::sense();
	s["channel"] = "/joint_speeds";
	s["profile"] = "axon/joint_speeds";
	for (Json::Value &c : s["components"])
		c["unit"] = "rad/s";
	return s;
}
Json::Value painSaid()
{
	Json::Value s = vector("/pain", "base", "axon/pain", { { "strength", "fraction" }, { "from.x", "1" }, { "from.y", "1" }, { "from.z", "1" }, { "part", "category" } });
	for (const std::string &part : senses::PARTS)
		s["components"][4]["categories"].append(part);
	return s;
}
Json::Value hurtSaid() { return text("/hurt", "It's been hurt: { lost, how: struck, fall, touched, drowning or hurt, what?, part?, way?, entity?, by?, health: what's left, of 20 }"); }
Json::Value soundsSaid() { return text("/sounds", "It hears something: { what, way?, away?: about how far, m, loud: 0 to 1 }; no way: it's at its ear"); }
Json::Value heldSaid()
{
	return vector("/held", nullptr, "axon/held", { { "slot", "count" }, { "item", "count" }, { "count", "count" }, { "wear", "fraction" }, { "reach", "m" }, { "swing", "s" }, { "digging", "fraction" } });
}
Json::Value slotsSaid()
{
	Json::Value s = vector("/slots", nullptr, "terraverse/slots", {});
	for (const std::string &name : senses::slotsSaid()) {
		Json::Value c;
		c["name"] = name;
		c["unit"] = "count";
		s["components"].append(c);
	}
	return s;
}
Json::Value thingsSaid() { return text("/things", "What it has has changed: { gained?, lost?, broke? }, each [{ item, count }]"); }
Json::Value aroundSaid()
{
	return text("/around", "How things stand about it, when they change: { threats: [{ entity, name, away, way, health }], the nearest first; night; hour; weather?: dry, rain or snow; temperature?: °C }");
}

const std::vector<Known> &known()
{
	static const std::vector<Known> table = {
		{ "imu", imuSaid, senses::imu, 20 },
		{ "contact", contactSaid, senses::contact, 20 },
		{ "interoception", interoceptionSaid, senses::interoception, 4 },
		{ "position", positionSaid, senses::position, 20 },
		{ "blocks", blocksSaid, senses::blocks, 2 },
		{ "chat", chatSaid, senses::chat, 0 },
		{ "joints", rig::sense, senses::joints, 20 },
		{ "joint_speeds", jointSpeedsSaid, senses::jointSpeeds, 20 },
		{ "touch", touchSaid, senses::touch, 20 },
		{ "pain", painSaid, senses::pain, 0 },
		{ "hurt", hurtSaid, senses::hurt, 0 },
		{ "sounds", soundsSaid, senses::sounds, 0 },
		{ "held", heldSaid, senses::held, 10 },
		{ "slots", slotsSaid, senses::slots, 4 },
		{ "things", thingsSaid, senses::changes, 0 },
		{ "around", aroundSaid, senses::around, 0 },
	};
	return table;
}

} // namespace

} // namespace headless
