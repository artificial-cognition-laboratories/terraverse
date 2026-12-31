// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/skills/reach.h"
#include <string>

namespace headless::skills {

std::unique_ptr<Skill> place(Args &args, const With &with, const Now &now);
// An item it has (by its name) put at a place; none: on clear ground by it.
std::unique_ptr<Skill> placing(const With &with, const std::string &item, std::optional<v3s16> at);
// The faces round a place that something put there goes against.
Reach::Opts against(const With &with, v3s16 at);

} // namespace headless::skills
