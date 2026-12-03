// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/fixed/fixed.h"
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>

/*
	The star a system is laid out round, and the system's share of a world
	code (SystemSeed): what the system model needs from a code, and nothing of
	the land. terragen's WorldCode carries one (WorldCode::system()).
*/
namespace terragen {

// A world code that can't be read. The message is meant for the player.
struct CodeError : std::runtime_error
{
	using std::runtime_error::runtime_error;
};

struct Star
{
	const char *id;
	fix least, mass, most; // solar masses: the class's range, and its usual one
};

// Spectral classes, coolest to hottest; the index is what a world code stores.
// Must match ui/src/system/stars.ts STAR_CLASSES.
constexpr int STAR_COUNT = 7;
extern const Star STARS[STAR_COUNT];

// How bright a star of this mass is (the Sun = 1). Saturates at 32 000 Suns,
// which only the heaviest O stars reach: nothing is left to tell apart by then.
fix luminosity(fix mass);
// How long it shines, billions of years: heavy stars burn out fast.
fix lifetime(fix mass);

// A second star. Close: the planets go round both. Wide: round the first, the
// other a brilliant star. Stored in a code's params after the style, in this order;
// must match ui/src/system/stars.ts.
enum class Pairing : uint8_t { None, Close, Wide, Count };
struct Companion
{
	Pairing kind = Pairing::None;
	int32_t type = 0;   // index into STARS
	fix mass = 0;       // solar masses, in its class's range
	fix separation = 0; // AU between the stars
};

// How the seed lays out a system with no bodies of its own in the code. Home
// is the one fixed system, what a code with no settings means; must match
// ui/src/worldgen/config.ts SYSTEM_STYLES.
enum class SystemStyle : uint8_t { Home, SunLike, Random, Binary, Double, Harsh, Count };

// A body's land settings as a code stores them (continents .. ores), in order.
constexpr size_t LAND_FIELDS = 10;
using LandBytes = std::array<uint8_t, LAND_FIELDS>;

// The system's share of a world code
struct SystemSeed
{
	uint32_t seed_hash = 0;
	SystemStyle style = SystemStyle::Home;
	const Star *star = nullptr;
	fix star_mass = 0, metallicity = 0, age = 0, activity = 0;
	Companion companion; // as the code says; none and style Binary: the seed's (SystemSpec::companionOf)
	std::vector<uint8_t> bodies; // the system as edited; empty: as the style lays it out
	fix tilt = 0;
};

} // namespace terragen
