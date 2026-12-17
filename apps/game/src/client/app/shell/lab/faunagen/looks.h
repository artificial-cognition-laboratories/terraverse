// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <array>

namespace lab::faunagen {

// How a creature in the lab is drawn: in cubes at a grain, or its bones alone (what the cubes ride).
enum class Look
{
	Cubes,
	Fine,
	Bones,
};

struct LookRow
{
	const char *id;
	const char *label;
	float grain; // m: a cube's side (0: its bones, as beams)
};

// clang-format off
inline const std::array<LookRow, 3> LOOKS = {{
	{ "cubes", "1/16",  1.0f / 16 }, // the world's grain: as the game would draw it
	{ "fine",  "1/32",  1.0f / 32 }, // finer, to judge a small creature by
	{ "bones", "Bones", 0 },
}};
// clang-format on

} // namespace lab::faunagen
