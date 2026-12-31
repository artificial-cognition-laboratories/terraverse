// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// One sense of a body: a leaf each, in its own file, all listed in senses.cpp's table.
#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/client/app/headless/place.h"
#include "src/client/app/headless/senses/happened.h"
#include "src/client/app/headless/skills/skill.h"
#include <json/json.h>
#include <memory>
#include <optional>
#include <vector>

class Client;
class LocalPlayer;
class UiValues;

namespace headless {

class Aware;
class Hands;
class Things;

// The player as it is after a step: what every sense reads from.
struct Moment
{
	Client &client;
	LocalPlayer &player;
	float dtime;      // s
	float yaw, pitch; // degrees, the engine's: + left, + down
	const Happened &happened;
	const Hands &hands;
	const Things &things;
	const UiValues &told; // what the server's told its page
	const Aware *aware;   // none: a fit with nothing that goes by what's about
};

class Sense
{
public:
	virtual ~Sense() = default;
	// Every step, due or not: for one that needs what came before.
	virtual void step(const Moment &) {}
	// Its readings now, each what a reading carries: { v } or { text }. Called when it's due.
	virtual std::vector<Json::Value> read(const Moment &now) = 0;
};

namespace senses {

std::unique_ptr<Sense> imu();
std::unique_ptr<Sense> contact();
std::unique_ptr<Sense> interoception();
std::unique_ptr<Sense> position();
std::unique_ptr<Sense> joints();
std::unique_ptr<Sense> blocks();
std::unique_ptr<Sense> chat();
std::unique_ptr<Sense> touch();
std::unique_ptr<Sense> jointSpeeds();
std::unique_ptr<Sense> pain();
std::unique_ptr<Sense> hurt();
std::unique_ptr<Sense> sounds();
std::unique_ptr<Sense> held();
std::unique_ptr<Sense> slots();
std::unique_ptr<Sense> changes();
std::unique_ptr<Sense> around();
// The parts of a body a hurt can be to, in /pain's order.
extern const std::vector<std::string> PARTS;
// /slots' components, in order.
std::vector<std::string> slotsSaid();
// How far round the body /blocks reads, nodes: a cube 2r+1 wide.
constexpr int BLOCKS_REACH = 3;

constexpr float RAD = 0.01745329f;
inline Json::Value vector(std::initializer_list<float> v)
{
	Json::Value out;
	out["v"] = place::list(v);
	return out;
}

} // namespace senses

} // namespace headless
