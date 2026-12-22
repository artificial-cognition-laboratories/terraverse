// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/fixed/fixed.h"
#include "library/universe/space/system/system.h"
#include "library/universe/worlds/gen/terra/terragen/tuning.gen.h"
#include <array>
#include <optional>
#include <string>
#include <stdexcept>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace terragen {

// The world code's version: what a code is written as (TF30.…). Bumped with any change to what a code makes, so a
// code never silently changes meaning; older ones are refused, saying so
constexpr int VERSION = 30;
// A code's version's number (TF30: 30), or none if it isn't one ("TF" and digits)
std::optional<int> versionOf(const std::string &version);

/*
	A decoded world code: TF30.<seed>.<params>[.<bodies>], as ui/src/worldgen/config.ts
	writes it. (TF1: sprint 1, without water or exact land; TF2: sprint 2, before
	plates and geology; TF3: sprint 9, before the climate; TF4: sprint 13, before the ocean currents; TF5: sprint 14, on the flat map before the sphere; TF6: sprint 86, places to 1/65 536 of the radius; TF7: sprint 87, before the plates had a history; TF8: sprint 89, before the energy-balance climate; TF9: before stars had classes; TF10: before the code carried the system; TF11: before the home followed its card; TF12: before each body had its own land; TF13: before the winds followed a body's day; TF20: sprint 110, before the rivers' levels came from the network; TF21: sprint 110, before the rivers wandered and each level branched; TF24: sprint 134, before a stream's water stood at its surface, not half a block over it; TF25: sprint 140, before a world's plants were hundreds of species, drawn as communities, some bearing fruit; TF27: sprint 176, before a world grew the species
	its mods declare, every one rooted, flared and fruiting as the floragen lab draws them; TF28: sprint 192, before its rocks were the matter's blends, fourteen more of them, and its ores drawn in their rock; TF29: sprint 193, before most land was grassed and the small plants grew wild where they belong.)
	Parameters are kept as the fixed values their quantized bytes stand for,
	so the same code always gives exactly the same numbers.
*/
// What ground is where nothing lives: the home's soil, or another body's
// bare rock, sand or ice by its kind, or regolith (rock ground to dust by
// impacts, where no air stops them).
// Rust: dust reddened where water once rusted the iron. Sulfur: what eruptions
// snow over a body's plains.
enum class Surface : uint8_t { Soil, Rock, Sand, Ice, Regolith, Rust, Sulfur };

// How a body's crust moves: plates that drift, collide and part, or one shell
// that stays put (a stagnant lid: the Moon, Mars, Venus).
enum class Regime : uint8_t { Plates, Lid };

// Which processes shape a body's land (planning/sprint-92-body-settings.md):
// the body card's, never chosen by the body's name. Not in the code's text:
// every body's come from its card (processesOf), the home's as the code is decoded.
struct Processes
{
	Regime regime = Regime::Plates;
	bool water = true; // liquid water at the surface: seas, rain, rivers, lakes, erosion
	bool life = true;  // soil, plants and the climate's biomes
	Surface bare = Surface::Soil;
	// Impacts (planning/sprint-94-impacts.md): the share of the craters the
	// surface keeps (what water, plates and volcanism haven't worn or
	// recycled: Earth's), the smallest that get through the air (metres), and
	// the pull that shapes them (Earth = 1)
	fix craters = ratio(1, 1200); // (as worlds.cpp makes it: water ÷400, plates ÷3)
	int32_t smallest_crater = 100;
	fix gravity = ONE;
	// Flooding (planning/sprint-95-maria.md): the share of a lid's surface
	// lava once covered (maria), and the share of the craters made after it
	// (with none, every crater is as old as the ground: none lie on lava)
	fix flooding = 0;
	fix young = 0;
	// An ice crust (planning/sprint-98-ice.md): ice flows, so its relief sags
	// (the share of a rock crust's it keeps; ONE is rock, and rock underfoot),
	// and how hard tides flex it, which cracks and breaks the shell
	fix stiff = ONE;
	fix flexing = 0;
	// A rock lid's own (planning/sprint-99-lids.md): how long plumes rose from a
	// thick mantle (Gyr; none: no rise, no shields), how long it held seas that
	// are gone (Gyr), and how fast eruptions bury it (interior heat, Earth = 1)
	fix plumes = 0;
	fix ancient_water = 0;
	fix eruptions = 0;
	// Kelvin its surface is above Earth's on its card: star, orbit and air
	// together, what the climate is pushed by (planning/arc-systems.md)
	fix warming = 0;
	// How it turns (planning/arc-systems.md): hours a turn takes, what sets its
	// winds; one face to the star, its climate centred on the point under it
	// (Dir +x, longitude 0); and how well its air carries heat round to the night
	fix day = toFix(24);
	bool facing_star = false;
	fix carrying = ONE;
};

// How the land stands: as the planet made it, or at one level all the way round
// (a flat world: planet/shape/flat.h). The home's alone, from the code's last
// params byte; a code without it is a planet's, as every code before it was.
enum class Relief : uint8_t { Planet, Flat, Count };

/*
	A world that isn't a planet (planning/sprint-188-world-shapes.md): a bounded piece of
	flat land, one up, bedrock at its bottom, void past its edge. A disc is round from above,
	a cube square, as deep as it's across. Its land is the code's planet's, cut out at a
	place and laid flat (Terrain), or noise made of the code's land settings alone (Noise).
	In the code: seven bytes after everything else in the params, only when it's one.
*/
enum class PlaneShape : uint8_t { Disc = 1, Cube, End };
enum class PlaneLand : uint8_t { Terrain, Noise, Count };
// Blocks across a plane may be: the byte in the code is the index.
constexpr std::array<int32_t, 8> PLANE_SIZES = { 128, 256, 512, 1024, 2048, 4096, 8192, 16384 };
struct Plane
{
	PlaneShape shape = PlaneShape::Disc;
	int32_t across = 512;            // blocks: a disc's diameter, a cube's side
	PlaneLand land = PlaneLand::Terrain;
	fix latitude = 0, longitude = 0; // where on the planet its land is cut from (Terrain)

	// blocks of ground from its sea level down to its bedrock
	int32_t depth() const { return shape == PlaneShape::Cube ? across : across / 4; }
	// whether a column (blocks from its middle) is in it
	bool holds(int32_t x, int32_t z) const
	{
		const int64_t h = across / 2;
		if (shape == PlaneShape::Cube)
			return x >= -h && x < h && z >= -h && z < h;
		const int64_t dx = 2 * (int64_t)x + 1, dz = 2 * (int64_t)z + 1; // (column centres)
		return dx * dx + dz * dz <= 4 * h * h;
	}
};

// What a body has when nobody has set its land.
LandBytes defaultLand();
// FNV-1a: the same on every machine, unlike std::hash.
uint32_t hashOf(const std::string &bytes);
// The tuning this build ships (tuning.gen.h's values): what a code means here.
const std::shared_ptr<const tuning::Tuning> &shippedTuning();
// A tuning's mark on what's kept of a world: none where it's the build's (on
// the tier given, or all), so a shipped world's keys never change.
std::string tuned(const tuning::Tuning &t, std::optional<tuning::Tier> tier = std::nullopt);

struct WorldCode
{
	std::string text;      // the code itself, exactly as given
	std::string grid_key;  // what the world model's grid is kept by: what decides the land, not the whole system
	std::string seed;      // as typed (UTF-8)
	uint32_t seed_hash;    // FNV-1a of the seed's bytes: terragen's randomness
	int32_t size;          // blocks per side
	const Star *star;
	fix star_mass;         // solar masses, in its class's range
	fix metallicity;       // [Fe/H]: dex against the Sun's, −1..0.5
	fix age;               // the system's, billions of years; no more than the star's life
	fix activity;          // 0..1: how hard its wind blows
	SystemStyle style = SystemStyle::Home;
	Companion companion; // as the code says; none and style Binary: the seed's (SystemSpec::forWorld)
	std::vector<uint8_t> bodies; // the system as edited (SystemSpec::read); empty: as the style lays it out
	int32_t continents;    // 1..16
	fix land, coast, mountains, roughness; // 0..1
	fix temperature, humidity;             // −1..1
	fix rivers, caves, ores;               // 0..1
	fix tilt;              // degrees: the code's own for a laid-out system, an edited system's home's otherwise
	int32_t year;          // days, 8..128: a calendar's compression of the real orbit
	Relief relief = Relief::Planet;
	std::optional<Plane> plane; // none: a planet, as every code before sprint 188
	Processes processes; // not in the text (see Processes)
	// The generator's tuning it's made with (planning/sprint-172-terragen-lab.md):
	// the build's own, or a lab's. Not in the text either: a code means the land
	// this build's tuning makes of it, so what's kept of a world is kept by key().
	std::shared_ptr<const tuning::Tuning> tuning = shippedTuning();

	// fails with one of its errors.json (or the system's, library/universe/space/system/errors.json)
	static WorldCode decode(const std::string &code, std::shared_ptr<const tuning::Tuning> tuning = shippedTuning());
	// What a world made of this is kept by: its text, and its tuning's hash
	// when that isn't what the build ships (so a shipped world's key never changes).
	std::string key() const;
	void setLand(const LandBytes &bytes);
	// Sets grid_key from what decides the land: the seed, settings and card,
	// so an edit elsewhere in the system doesn't rebuild this body; and the
	// grid's tuning, where it isn't the build's.
	void keepGrid();
	// the system's share of it: what SystemSpec lays out (systemOf, worlds.h)
	SystemSeed system() const;
};

} // namespace terragen
