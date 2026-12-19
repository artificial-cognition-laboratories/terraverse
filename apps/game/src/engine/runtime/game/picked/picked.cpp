// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/picked/picked.h"
#include <stdexcept>

namespace picked {

std::vector<bool> read(const std::string &text)
{
	std::vector<bool> out;
	for (const char c : text) {
		int v;
		if (c >= '0' && c <= '9')
			v = c - '0';
		else if (c >= 'a' && c <= 'f')
			v = c - 'a' + 10;
		else
			throw std::invalid_argument("picked: '" + text + "' isn't hex");
		for (int bit = 0; bit < 4; bit++)
			out.push_back((v >> bit) & 1);
	}
	return out;
}

std::string text(const std::vector<bool> &picked)
{
	size_t end = picked.size();
	while (end > 0 && !picked[end - 1])
		end--;
	std::string out;
	for (size_t i = 0; i < end; i += 4) {
		int v = 0;
		for (int bit = 0; bit < 4 && i + bit < end; bit++)
			v |= picked[i + bit] << bit;
		out += "0123456789abcdef"[v];
	}
	return out;
}

} // namespace picked
