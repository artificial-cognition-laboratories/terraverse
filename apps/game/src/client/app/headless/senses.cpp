// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/senses.h"
#include "src/client/app/headless/rig.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/platform/base/exceptions.h"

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

Senses::Senses(Opts o) :
	m_client(o.client)
{
	if (o.fit.senses)
		for (const auto &[name, asked] : *o.fit.senses) {
			bool is = false;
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
				if (c["unit"] != "bool")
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

std::vector<Json::Value> Senses::read(float dtime, unsigned long long now, float yaw, float pitch)
{
	const Moment moment{ .client = m_client, .player = *m_client.getEnv().getLocalPlayer(), .dtime = dtime, .yaw = yaw, .pitch = pitch };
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
					if (has.declared["components"][i]["unit"] != "bool")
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
	};
	return table;
}

} // namespace

} // namespace headless
