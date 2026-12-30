// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What a body has of itself but its motion: what it touches, how it is, where it is, how it's posed.
#include "src/client/app/headless/senses/sense.h"
#include "src/client/app/headless/rig.h"
#include "src/client/world/objects/content_cao.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/player/figure.h"
#include "src/client/world/session/client.h"
#include "src/engine/platform/base/constants.h"

namespace headless::senses {

namespace {

class Contact : public Sense
{
public:
	std::vector<Json::Value> read(const Moment &now) override
	{
		return { vector({ now.player.touching_ground ? 1.f : 0.f, now.player.is_climbing ? 1.f : 0.f, now.player.in_liquid ? 1.f : 0.f }) };
	}
};

class Interoception : public Sense
{
public:
	std::vector<Json::Value> read(const Moment &now) override
	{
		return { vector({ std::min(1.f, now.player.hp / (float)PLAYER_MAX_HP_DEFAULT),
			std::min(1.f, now.player.getBreath() / (float)PLAYER_MAX_BREATH_DEFAULT), now.player.isDead() ? 1.f : 0.f }) };
	}
};

class Position : public Sense
{
public:
	std::vector<Json::Value> read(const Moment &now) override
	{
		const v3f at = place::said(now.player.getPosition() / BS);
		return { vector({ at.X, at.Y, at.Z, now.yaw * RAD, now.pitch * RAD }) };
	}
};

// Every joint of the figure, once the game has posed it (rig.h).
class Joints : public Sense
{
public:
	std::vector<Json::Value> read(const Moment &now) override
	{
		const GenericCAO *cao = now.player.getCAO();
		const Figure *figure = cao ? cao->figure() : nullptr;
		if (!figure)
			return {};
		Json::Value r;
		r["v"] = Json::Value(Json::arrayValue);
		for (const float a : rig::angles(figure->bones()))
			r["v"].append(a);
		return { r };
	}
};

} // namespace

std::unique_ptr<Sense> contact() { return std::make_unique<Contact>(); }
std::unique_ptr<Sense> interoception() { return std::make_unique<Interoception>(); }
std::unique_ptr<Sense> position() { return std::make_unique<Position>(); }
std::unique_ptr<Sense> joints() { return std::make_unique<Joints>(); }

} // namespace headless::senses
