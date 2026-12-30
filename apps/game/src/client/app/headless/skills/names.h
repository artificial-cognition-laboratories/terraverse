// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What a mind calls a block, to the blocks the world has: "oak log", "water", "tag:tree", "core:stone".
#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <string>
#include <vector>

class NodeDefManager;

namespace headless::skills::names {

/*
	The blocks a word or two means: the one of just that name; or, by a tag, all that have it; or all whose name or
	description has every word of it. Empty: the world has none such.
*/
std::vector<u16> blocks(const NodeDefManager &ndef, const std::string &said);
// Names near what was said, for one that means nothing here: at most `count`.
std::vector<std::string> like(const NodeDefManager &ndef, const std::string &said, size_t count);
// Whether something else's name (a creature's, an item's) has every word.
bool matches(const std::string &name, const std::string &said);

} // namespace headless::skills::names
