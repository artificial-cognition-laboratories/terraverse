// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <string>
#include <string_view>

/*
	Counters: a value reported by any thread (blocks drawn, draw calls,
	packets), folded into one figure per frame for the debugger.
*/
namespace trace {

// How a counter's reports within one frame make its value for that frame.
enum class Fold : u8 { Sum, Mean, Max, Last };

// A trailing unit, "[#]" or "[us]", is kept apart from the name (unitOf).
void count(std::string_view name, double value, Fold fold);
// A counter's unit, as its name gave it ("#", "us", "%"), or "" when none.
std::string unitOf(u32 id);

} // namespace trace
