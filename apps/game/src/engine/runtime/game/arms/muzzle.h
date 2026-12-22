// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <cmath>
#include <json/json.h>
#include <optional>

/*
	Where a player's shot or spell leaves from (sprint 191): the muzzle of what they hold, as their client draws it
	("from", nodes). Taken only from near enough their eyes (REACH: as far as an arm and what it holds go), else
	none, and the shot leaves from ahead of the eyes as before.
*/
namespace muzzle {

constexpr float REACH = 1.5f; // nodes from the eyes

inline std::optional<v3f> of(v3f eye, const Json::Value &payload)
{
	const Json::Value &f = payload["from"];
	if (!f.isArray() || f.size() != 3 || !f[0].isNumeric() || !f[1].isNumeric() || !f[2].isNumeric())
		return std::nullopt;
	const v3f from(f[0].asFloat(), f[1].asFloat(), f[2].asFloat());
	if (!std::isfinite(from.X) || !std::isfinite(from.Y) || !std::isfinite(from.Z) || from.getDistanceFrom(eye) > REACH)
		return std::nullopt;
	return from;
}

} // namespace muzzle
