// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <optional>
#include <string>

class NodeDefManager;
namespace matter { class Matter; }

/*
	How hard each block that's cracked is to break (sprint 204): its `level`, the grade of the rock it's of
	(gear::rockGrade, by the strength its blend says), which a tool's own grade (its caps' maxlevel) is held against
	(getDigParams). Set once every block's registered, and sent with the definitions: the client works out the same
	time to dig it. One whose definition gives a level keeps it.
*/
namespace hardness {

void grade(NodeDefManager &ndef, const matter::Matter &table);
// MPa to crush a blend or a substance; none if it says none
std::optional<double> strength(const std::string &id, const matter::Matter &table);

} // namespace hardness
