// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Somewhere gone to by whatever way can be made (sprint 210): dug through and built over, where walking doesn't do.
#pragma once

#include "src/client/app/headless/skills/going.h"
#include <string>

namespace headless::skills {

struct Cuts
{
	bool digs = false, builds = false;
};

/*
	The way's found with what it could do to the ground (navigate::works): walked to where the first of that is, that's
	done, and the way's found again, from what it's then seen. Only the land's own blocks are dug (core:, never a trunk),
	so nothing anyone's built is, and only those are built with.
*/
std::unique_ptr<Skill> cutting(const With &with, Cuts cuts, std::future<std::vector<navigate::Goal>> goals, const std::string &none);

} // namespace headless::skills
