// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v2d.h"
#include <optional>
#include <string>

namespace weatherheard {

// The wind in the weather the server tells a player (set_ui "weather", server/runtime/weather/tell.cpp): m/s east
// and north; none for no weather (null: in space, off a terra world). Throws std::invalid_argument for a value that
// isn't one.
std::optional<v2f> wind(const std::string &json);

} // namespace weatherheard
