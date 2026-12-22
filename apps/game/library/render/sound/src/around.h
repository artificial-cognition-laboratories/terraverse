// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/sound/src/voice.h"
#include <string_view>
#include <vector>

namespace sound::space {

// What the bed hears of the surroundings (sprint 189), from the same rays the echo is made from.
struct Around
{
	float leaves; // 0..1: the rays that met leaves first, the nearer counting more
	float open;   // 0..1: the rays that got away to the sky
};
Around around(const std::vector<Path> &paths);

/*
	Made-up places, as rays out from an ear would find them: for hearing a sound somewhere without a world (the
	sound lab), and for tests. Each is plain data: the way to name one, and its paths.
*/
namespace places {
enum class Place { PLAIN, WOOD, CLIFF, HALL, CAVE };
struct Named
{
	Place place;
	const char *name;  // plain, wood, cliff, hall, cave
	const char *about; // for people
};
inline constexpr Named ALL[] = {
	{Place::PLAIN, "plain", "open grass, the sky all round"},
	{Place::WOOD, "wood", "among trunks, under leaves"},
	{Place::CLIFF, "cliff", "a plain with a stone face 20 m off"},
	{Place::HALL, "hall", "a stone room 6 m across, shut"},
	{Place::CAVE, "cave", "a long stone passage, a mouth far off"},
};
// The place called `name`, or none.
std::optional<Place> named(std::string_view name);
std::vector<Path> paths(Place place);
} // namespace places

} // namespace sound::space
