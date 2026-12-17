// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <string>
#include <vector>

/*
	Which of a plant's fruit are picked (sprint 178): kept in its foot node's metadata under KEY, so it's saved with the
	map and sent to clients with the block. By flora::Graph::fruits, as hex digits, four fruit to a digit, the first
	the lowest bit; a plant none have been picked from has none.

	TEMP(2026-12-16): picked stays picked until ripening is the calendar's (sprint 171 step 3), which grows it again.
*/
namespace picked {

constexpr const char *KEY = "picked";

// Throws std::invalid_argument on a digit that isn't hex.
std::vector<bool> read(const std::string &text);
// Trailing unpicked fruit left off: none picked is "".
std::string text(const std::vector<bool> &picked);

} // namespace picked
