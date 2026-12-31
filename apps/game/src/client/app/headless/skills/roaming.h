// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The skills about places (sprint 210): finding new ones, and keeping them in mind.
#pragma once

#include "src/client/app/headless/skills/skill.h"

namespace headless::skills {

// Each reads its args, throwing a Refusal for ones it can't take.
std::unique_ptr<Skill> explore(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> remember(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> places(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> forget(Args &args, const With &with, const Now &now);

} // namespace headless::skills
