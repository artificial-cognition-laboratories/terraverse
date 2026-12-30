// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The skills with the legs: one at a time has them.
#pragma once

#include "src/client/app/headless/skills/skill.h"

namespace headless::skills {

// Each reads its args, throwing a Refusal for ones it can't take.
std::unique_ptr<Skill> goTo(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> follow(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> lookAt(Args &args, const With &with, const Now &now);

} // namespace headless::skills
