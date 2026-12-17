// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

namespace lab::floragen {

// The size classes a species is found in (planning/sprint-173-floragen-lab.md), each the box it must grow inside:
// its half-width and height, blocks (none: any size). How a player uses a plant follows from its class.
struct Size
{
	const char *id, *label;
	float half, tall;
};
inline constexpr Size SIZES[] = {
	{ "any", "Any size", 0, 0 },
	{ "ground", "Ground: inside a node", 0.5f, 1.f },
	{ "bush", "Bush: about a node", 0.75f, 1.5f },
	{ "shrub", "Shrub: up to 3 m", 1.5f, 3.f },
	{ "tree", "Tree", 8.f, 40.f },
};
inline constexpr int SIZE_COUNT = sizeof(SIZES) / sizeof(SIZES[0]);

} // namespace lab::floragen
