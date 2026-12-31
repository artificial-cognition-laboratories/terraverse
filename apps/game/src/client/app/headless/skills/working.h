// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The skills that work on the world with the hands (sprint 210): dig it, use what's in it.
#pragma once

#include "src/client/app/headless/skills/skill.h"

namespace headless::skills {

// Each reads its args, throwing a Refusal for ones it can't take.
std::unique_ptr<Skill> dig(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> use(Args &args, const With &with, const Now &now);

} // namespace headless::skills
