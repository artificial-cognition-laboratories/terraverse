// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/arms/firing.h"

#include "src/client/app/shell/host/ui.h"
#include "src/engine/runtime/game/arms/motion.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/items/inventory.h"
#include <algorithm>
#include <cmath>
#include <json/json.h>

namespace arms {

namespace {
constexpr float TAKE = 30; // of the recoil owed taken a second: it's over in a few frames
Gun gunOf(const Json::Value &told);
} // namespace

bool Firing::update(float dtime, Button dig, const Sight::Aim &aim)
{
	std::string name;
	const Held h = held(&name);
	const bool pressed = dig == Button::Down && m_was == Button::Up;
	m_was = dig;
	m_wait = std::max(m_wait - dtime, 0.f);
	m_heat = bloom::cooled(m_heat, dtime);
	if (h == Held::Nothing)
		return false;
	if (h == Held::Grenade && pressed)
		send("arms.throw", aim);
	if (h == Held::Detonator && pressed)
		send("arms.detonate", aim);
	if (h == Held::Spout) {
		// poured while it's held, at its rate, while the server says there's some in it (sprint 189)
		const Json::Value &told = m_opts.ui.get("arms.spout");
		const bool some = told.isObject() && told["spout"].asString() == name && told["litres"].asFloat() > 0;
		if (dig == Button::Down && some && m_wait <= 0) {
			send("arms.fire", aim);
			m_wait = 1 / std::max(m_opts.ui.get("arms")["spouts"][name]["rate"].asFloat(), 0.1f);
		}
		return true;
	}
	if (h != Held::Gun)
		return true;
	// what's loaded: the server's count when it's new, else ours since
	const Json::Value &told = m_opts.ui.get("arms.held");
	const std::string as_told = told.toStyledString();
	if (as_told != m_told) {
		m_told = as_told;
		m_loaded = told["gun"].asString() == name ? told["loaded"].asInt() : -1;
	}
	const Json::Value &gun = m_opts.ui.get("arms")["guns"][name];
	const bool fires = dig == Button::Down && (gun["auto"].asBool() || pressed);
	if (!fires || m_wait > 0 || m_loaded == 0 || told["reloading"].asBool())
		return true;
	send("arms.fire", aim);
	m_wait = 1 / std::max(gun["rate"].asFloat(), 0.1f);
	m_owed_kick += gun["kick"].asFloat();
	m_heat = bloom::fired(gunOf(gun), m_heat);
	if (m_loaded > 0)
		m_loaded--;
	return true;
}

bool Firing::reload()
{
	if (const Held h = held(nullptr); h != Held::Gun && h != Held::Spout)
		return false;
	send("arms.reload", std::nullopt);
	return true;
}

float Firing::kick(float dtime)
{
	const float now = m_owed_kick * std::min(dtime * TAKE, 1.f);
	m_owed_kick -= now;
	return now;
}

std::optional<float> Firing::reticle(float fov_y) const
{
	std::string name;
	if (held(&name) != Held::Gun)
		return std::nullopt;
	const float cone = bloom::cone(gunOf(m_opts.ui.get("arms")["guns"][name]), motionOf(*m_opts.client->getEnv().getLocalPlayer()), m_heat);
	return std::tan(cone * (float)M_PI / 180) / std::tan(fov_y / 2);
}

Firing::Held Firing::held(std::string *name) const
{
	LocalPlayer *player = m_opts.client->getEnv().getLocalPlayer();
	ItemStack selected, hand;
	const std::string item = player->getWieldedItem(&selected, &hand).name;
	if (name)
		*name = item;
	const Json::Value &arms = m_opts.ui.get("arms");
	if (item.empty() || !arms.isObject())
		return Held::Nothing; // (not told yet)
	if (arms["guns"].isMember(item))
		return Held::Gun;
	if (arms["spouts"].isMember(item))
		return Held::Spout;
	const auto in = [&](const Json::Value &list) {
		return std::any_of(list.begin(), list.end(), [&](const Json::Value &v) { return v.asString() == item; });
	};
	if (in(arms["grenades"]))
		return Held::Grenade;
	if (in(arms["detonators"]))
		return Held::Detonator;
	return Held::Nothing;
}

void Firing::send(const std::string &event, const std::optional<Sight::Aim> &aim) const
{
	Json::Value payload;
	if (aim) {
		// along the aim, from the muzzle as it's drawn (sight.h); the server takes it from near enough the eyes
		for (const float f : { aim->dir.X, aim->dir.Y, aim->dir.Z })
			payload["aim"].append(f);
		for (const float f : { aim->from.X, aim->from.Y, aim->from.Z })
			payload["from"].append(f);
	}
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	m_opts.client->sendUiEvent(event, Json::writeString(writer, payload));
}

namespace {

// A gun as the server told it ("arms"): what its bloom reads
Gun gunOf(const Json::Value &told)
{
	return Gun{ .round = "", .shot = { .speed = told["speed"].asFloat(), .mass = told["mass"].asFloat(), .diameter = 0 },
		.rate = told["rate"].asFloat(), .automatic = told["auto"].asBool(), .pellets = (u16)told["pellets"].asUInt(),
		.spread = told["spread"].asFloat(), .magazine = (u16)told["magazine"].asUInt(), .reload = told["reload"].asFloat() };
}

} // namespace

} // namespace arms
