// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What the world does to a body, as it happens: hurts and sounds, each as numbers or in words.
#include "src/client/app/headless/senses/sense.h"
#include "src/client/app/headless/aware.h"
#include "src/client/world/objects/localplayer.h"
#include "src/engine/platform/base/constants.h"
#include <algorithm>
#include <cmath>

namespace headless::senses {

namespace {

constexpr float EYE = 1.6f; // over its feet, nodes

// Which way something is from the body, in its base's axes (flu): a unit vector, 0 when it's nowhere.
v3f toward(const Moment &now, const std::optional<v3f> &at)
{
	if (!at)
		return v3f(0);
	const v3f way = place::said(*at - now.player.getPosition() / BS - v3f(0, 1, 0));
	if (way.getLength() < 1e-3f)
		return v3f(0);
	const float yaw = now.yaw * RAD;
	const v3f forward(-std::sin(yaw), std::cos(yaw), 0), left(-std::cos(yaw), -std::sin(yaw), 0);
	return v3f(way.dotProduct(forward), way.dotProduct(left), way.Z) / way.getLength();
}

class Pain : public Sense
{
public:
	std::vector<Json::Value> read(const Moment &now) override
	{
		std::vector<Json::Value> out;
		for (const damage::Suffered &s : now.happened.hurts) {
			const v3f from = toward(now, s.from);
			const auto part = std::find(PARTS.begin(), PARTS.end(), s.part);
			out.push_back(vector({ std::min(1.f, s.lost / (float)PLAYER_MAX_HP_DEFAULT), from.X, from.Y, from.Z, part == PARTS.end() ? 0.f : (float)(part - PARTS.begin()) }));
		}
		return out;
	}
};

class Hurt : public Sense
{
public:
	std::vector<Json::Value> read(const Moment &now) override
	{
		std::vector<Json::Value> out;
		const v3f foot = now.player.getPosition() / BS;
		for (const damage::Suffered &s : now.happened.hurts) {
			Json::Value r;
			Json::Value &v = r["text"];
			v["lost"] = s.lost;
			v["how"] = s.how;
			if (!s.what.empty())
				v["what"] = s.what;
			if (!s.part.empty())
				v["part"] = s.part;
			if (s.from)
				v["way"] = skills::wayTo(v3f(0), (*s.from - foot - v3f(0, 1, 0)).normalize() * 10);
			if (s.by) {
				v["entity"] = s.by;
				// a blow says who's behind it, seen or not: felt, it's known of from now on
				if (const Others::Other *o = now.aware ? now.aware->others.find(s.by) : nullptr)
					v["by"] = o->name;
			}
			v["health"] = std::max(0, (int)now.player.hp);
			out.push_back(r);
		}
		return out;
	}
};

// Too far off to be made out, nodes, for a sound as loud as a voice; one twice as loud carries twice as far.
constexpr float CARRIES = 32;

class Sounds : public Sense
{
public:
	std::vector<Json::Value> read(const Moment &now) override
	{
		std::vector<Json::Value> out;
		const v3f ear = now.player.getPosition() / BS + v3f(0, EYE, 0);
		for (const Sound &s : now.happened.sounds) {
			const float away = s.at ? (*s.at - ear).getLength() : 0;
			if (s.name.empty() || away > CARRIES * s.loud)
				continue;
			Json::Value r;
			Json::Value &v = r["text"];
			v["what"] = s.name;
			if (s.at && away > 1.5f) {
				v["way"] = skills::wayTo(ear, *s.at);
				v["away"] = std::round(away); // (an ear's guess, not a measure)
			}
			v["loud"] = place::round(std::min(1.f, s.loud / std::max(1.f, away)));
			out.push_back(r);
		}
		return out;
	}
};

} // namespace

const std::vector<std::string> PARTS = { "all", "head", "body", "legs" };

std::unique_ptr<Sense> pain() { return std::make_unique<Pain>(); }
std::unique_ptr<Sense> hurt() { return std::make_unique<Hurt>(); }
std::unique_ptr<Sense> sounds() { return std::make_unique<Sounds>(); }

} // namespace headless::senses
