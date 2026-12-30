// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/truth.h"
#include "src/client/app/headless/place.h"
#include "src/client/world/objects/localplayer.h"
#include "src/engine/platform/base/constants.h"

namespace headless::truth {

Json::Value components()
{
	static constexpr struct { const char *name, *unit; } ALL[] = {
		{ "x", "m" }, { "y", "m" }, { "z", "m" }, { "vx", "m/s" }, { "vy", "m/s" }, { "vz", "m/s" }, { "yaw", "rad" }, { "pitch", "rad" },
		{ "health", "count" }, { "forward", "bool" }, { "back", "bool" }, { "left", "bool" }, { "right", "bool" }, { "jump", "bool" }, { "crouch", "bool" }, { "sprint", "bool" },
	};
	Json::Value list(Json::arrayValue);
	for (const auto &c : ALL) {
		Json::Value item;
		item["name"] = c.name;
		item["unit"] = c.unit;
		list.append(item);
	}
	return list;
}

Json::Value values(const LocalPlayer &player, const PlayerControl &pressed, float yaw, float pitch)
{
	constexpr float RAD = 0.01745329f;
	const v3f at = place::said(player.getPosition() / BS), speed = place::said(player.getSpeed() / BS);
	const auto held = [](bool key) { return key ? 1.f : 0.f; };
	return place::list({ at.X, at.Y, at.Z, speed.X, speed.Y, speed.Z, yaw * RAD, pitch * RAD, (float)player.hp,
		held(pressed.up > 0), held(pressed.down > 0), held(pressed.left > 0), held(pressed.right > 0),
		held(pressed.jump), held(pressed.sneak), held(pressed.aux1) });
}

} // namespace headless::truth
