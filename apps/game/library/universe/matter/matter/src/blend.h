// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace matter {

struct Substance;

// What a blend is: decides which fields it must have, and how the generator and painter treat it
enum class BlendKind : uint8_t { Rock, Sediment, Soil, Clay, Organic, Ceramic, Binder, Glass, Metal };

/*
	A blend: a named mixture of substances by mass, what a block is made of (sprint 192: rocks.json grown into
	blends.json). Its properties come from what's in it. Rocks and sediments weather, so they carry a grain
	(mm: what they break into) and how fast they crumble; soils and clays carry a grain too (their fine earth's).
	Not to be confused with Mixture (mixture.h): amounts reacting over time, in a crucible or a room.
*/
struct Blend
{
	struct Part
	{
		size_t substance;
		double share; // of its mass
	};
	std::string id, name;
	BlendKind kind = BlendKind::Rock;
	std::string origin;      // a rock's: igneous, metamorphic, sedimentary, sediment, impact; "" for the rest
	std::vector<Part> parts;
	double grain = 0;        // mm: its crystals', clasts' or particles' size; 0 for what has none (glass, metal)
	double crumbles = 0;     // a rock's or sediment's: how fast it falls apart, against granite
	double strength = 0;     // MPa: what it takes to crush it, so to dig it; every rock's, and what's built with. 0 where it isn't said
};

namespace blends {

// The table's blends, each part a substance of `substances`. Throws MatterError naming what's wrong.
std::vector<Blend> read(const Json::Value &table, const std::vector<Substance> &substances);
const char *name(BlendKind kind);
std::optional<BlendKind> kindOf(const std::string &name);

} // namespace blends

} // namespace matter
