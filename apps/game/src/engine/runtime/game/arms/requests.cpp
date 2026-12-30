// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/requests.h"
#include "src/engine/runtime/game/arms/muzzle.h"

#include "src/engine/runtime/game/arms/detonators.h"
#include "src/engine/runtime/game/arms/guns.h"
#include "src/engine/runtime/game/arms/spouts.h"
#include "src/engine/runtime/game/arms/throws.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/platform/system/log.h"
#include <cmath>
#include <optional>

namespace arms {

namespace {
// Where they aim, as the page sends it; none (and said) when it isn't a direction.
std::optional<v3f> aimOf(PlayerSAO &who, const Json::Value &payload);
} // namespace

bool Requests::answer(PlayerSAO &who, const std::string &name, const Json::Value &payload)
{
	if (name == "arms.reload") {
		o.spouts.holds(who) ? o.spouts.fill(who) : o.guns.reload(who);
		return true;
	}
	if (name == "arms.draw") {
		o.guns.draw(who);
		return true;
	}
	if (name == "arms.detonate") {
		o.detonators.press(who);
		return true;
	}
	if (name != "arms.fire" && name != "arms.throw")
		return false;
	if (const std::optional<v3f> aim = aimOf(who, payload))
		name == "arms.throw" ? o.throws.toss(who, *aim) : o.spouts.holds(who) ? o.spouts.pour(who, *aim) : o.guns.fire(who, *aim, muzzle::of(who.getEyePosition() / BS, payload));
	return true;
}

namespace {

std::optional<v3f> aimOf(PlayerSAO &who, const Json::Value &payload)
{
	const Json::Value &a = payload["aim"];
	if (!a.isArray() || a.size() != 3 || !a[0].isNumeric() || !a[1].isNumeric() || !a[2].isNumeric()) {
		warningstream << "arms: " << who.getPlayer()->getName() << " aimed at something that isn't a direction" << std::endl;
		return std::nullopt;
	}
	const v3f aim(a[0].asFloat(), a[1].asFloat(), a[2].asFloat());
	if (!std::isfinite(aim.X) || !std::isfinite(aim.Y) || !std::isfinite(aim.Z) || aim.getLengthSQ() < 0.5f || aim.getLengthSQ() > 2) {
		warningstream << "arms: " << who.getPlayer()->getName() << " aimed along something that isn't a unit vector" << std::endl;
		return std::nullopt;
	}
	return aim;
}

} // namespace

} // namespace arms
