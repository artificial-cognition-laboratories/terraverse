// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <array>
#include <cmath>

namespace lab::faunagen {

// What a creature in the lab walks over: one row each. Slopes and steps rise along the world's +z,
// the way it starts out facing.
enum class Ground
{
	Flat,
	Up,
	Down,
	Steps,
	Rough,
};

struct GroundRow
{
	const char *id;
	const char *label;
	bool stepped; // drawn as flat treads and risers, not a smooth sheet
	float (*height)(float x, float z);
};

// clang-format off
inline const std::array<GroundRow, 5> GROUNDS = {{
	{ "flat",  "Flat",       false, [](float, float) { return 0.0f; } },
	{ "up",    "Up 15°",     false, [](float, float z) { return z * 0.268f; } },
	{ "down",  "Down 15°",   false, [](float, float z) { return -z * 0.268f; } },
	{ "steps", "Steps",      true,  [](float, float z) { return std::floor(z / 0.5f) * 0.12f; } },
	{ "rough", "Rough",      false, [](float x, float z) {
		return 0.09f * std::sin(x * 1.7f) * std::cos(z * 1.3f) + 0.05f * std::sin(z * 3.1f + x * 0.7f); } },
}};
// clang-format on

} // namespace lab::faunagen
