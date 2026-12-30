// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The skills that only answer: what's here, what's seen, where something is. They move nothing.
#pragma once

#include "src/client/app/headless/skills/skill.h"

namespace headless::skills {

// Each reads its args, throwing a Refusal for ones it can't take.
std::unique_ptr<Skill> self(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> look(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> find(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> entities(Args &args, const With &with, const Now &now);

} // namespace headless::skills
