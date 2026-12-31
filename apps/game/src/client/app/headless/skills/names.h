// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What a mind calls a block, to the blocks the world has: "oak log", "water", "tag:tree", "core:stone".
#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <string>
#include <vector>

class IItemDefManager;
class NodeDefManager;
struct ContentFeatures;
namespace headless { class Things; }

namespace headless::skills::names {

/*
	The blocks a word or two means: the one of just that name; or, by a tag, all that have it; or all whose name has every
	word of it, or that have it as a tag when none does. What a block gives when it's dug counts as it: a trunk's a
	core:log to whoever's after one. Empty: the world has none such.
*/
std::vector<u16> blocks(const NodeDefManager &ndef, const std::string &said);
// What a block gives, dug: itself, unless it says; "": nothing.
std::string gives(const ContentFeatures &d);
// Names near what was said, for one that means nothing here: at most `count`.
std::vector<std::string> like(const NodeDefManager &ndef, const std::string &said, size_t count);
// Whether something else's name (a creature's, an item's) has every word.
bool matches(const std::string &name, const std::string &said);
/*
	Of what it carries, the thing that's meant: the one of just that name, one with a tag, or the shortest name with every
	word. Throws a Refusal, saying what it does have, when there's none.
*/
std::string carried(const Things &things, const IItemDefManager &idef, const std::string &said);

} // namespace headless::skills::names
