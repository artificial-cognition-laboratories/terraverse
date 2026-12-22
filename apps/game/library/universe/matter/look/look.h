// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// look's door: what a material looks like, painted from what it's made of (sprint 192).
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace Json { class Value; }

/*
	A block's face painted from its matter: a rock's minerals by share, the size of its grains and how
	they lie (its fabric), and what's grown through it (inclusions: an ore's grains, a gem's crystals,
	a vein). Nothing is drawn by hand: a new rock or ore is a line of data (assets/matter: blends.json,
	materials.json, looks.json) and its face follows.

	paint() is a pure function of a Material, a Style and a seed, in floats (it's only seen, it never
	decides the world), seeded by integer hashes so a tile is the same on every machine. Tiles wrap at
	their edges. Real grains are mostly far under a pixel at 16 a metre, so sizes in mm are drawn at a
	tuned scale (Style). No threads; a Catalogue is immutable once loaded and may be shared.
*/
namespace look {

// How light leaves its surface
enum class Lustre : uint8_t { Dull, Earthy, Vitreous, Resinous, Pearly, Waxy, Metallic, Adamantine };
// The shape it grows in, when it's a few grains in something else
enum class Habit : uint8_t { Grain, Crystal, Cube, Hexagon, Flake, Vein, Band, Nodule, Speck };
// How a rock's grains lie
enum class Fabric : uint8_t { Massive, Banded, Foliated, Clastic, Glassy, Loose, Fibrous, Fired, Metal, Clear, Vesicular };

// A mineral as it's seen
struct Mineral
{
	std::string id;             // its substance's
	uint32_t colour = 0x808080; // 0xRRGGBB, the substance's
	float density = 2700;       // kg/m³: a share by mass is drawn as its share of the volume
	float tint = 1;             // how strongly a little of it colours a fine-grained whole (the substance's)
	Lustre lustre = Lustre::Dull;
	float clarity = 0;          // 0 opaque .. 1 clear
	float vary = 0.1f;          // how far its colour wanders, grain to grain
	Habit habit = Habit::Grain;
	float relief = 0.3f;        // how far a grain of it stands proud
};

// What a material is: a matrix of minerals, and what's grown through it
struct Material
{
	struct Part
	{
		Mineral mineral;
		float share = 0; // of the matrix's mass
	};
	struct Inclusion
	{
		Mineral mineral;
		float share = 0;   // of the whole's mass: an ore's grade
		float size = 10;   // mm: a crystal across, a vein's width, a nodule's
		Habit habit = Habit::Crystal;
		float cluster = 0.3f; // 0 scattered evenly .. 1 in a few clumps
	};
	std::vector<Part> matrix;
	float grain = 1; // mm
	Fabric fabric = Fabric::Massive;
	std::vector<Inclusion> inclusions;
};

// How sizes are drawn: the painter's knobs, tuned by eye in the materials lab
struct Style
{
	int size = 16;          // pixels a side
	int samples = 2;        // painted at size × samples, averaged down
	float grain_px = 1.6f;  // a 1 mm grain's size in pixels at 16 a side
	float grain_power = 0.35f; // how much bigger a bigger grain is drawn (0: all the same)
	float inclusion_px = 1.0f; // a 1 mm inclusion's size in pixels at 16 a side
	float inclusion_power = 0.45f;
	float coverage = 0.9f;  // how much of a face an inclusion is seen to cover, against its true share
	float vein_scale = 2.5f; // how much wider a vein is drawn than it is
	float relief = 0.55f;   // how strongly height shades
	float sheen = 0.8f;     // how bright lustre's highlights are
	float outline = 0.35f;  // how dark an inclusion's rim is, so it reads against its rock
	float noise = 0.04f;    // the fine speckle every surface has
};

// A painted tile: size × size, RGBA bytes, rows from the top
struct Tile
{
	int size = 0;
	int height = 0; // rows, when it isn't square (0: size)
	std::vector<uint8_t> rgba;
};

// Which way a block's face looks
enum class Face : uint8_t { Top, Bottom, North, South, East, West };

// Where a tile is in the world: its block (metres, a block's lowest corner) and which face. Inclusions are
// placed by it, so no two blocks repeat, and veins are sheets through the world that each face cuts, so a vein
// runs on across blocks, thickening, thinning and breaking up as it goes.
struct Place
{
	int x = 0, y = 0, z = 0;
	Face face = Face::South;
};

Tile paint(const Material &material, const Style &style, uint32_t seed, const Place &place = {});

// A block's texture as the world draws it: SPAN blocks a side of faces, each painted where it stands, laid
// on the world's grid (a world-aligned tile) so no block beside another repeats it and a vein runs across them.
constexpr int SPAN = 4;
Tile block(const Material &material, const Style &style, uint32_t seed);
// A tile as a PNG file's bytes
std::string png(const Tile &tile);

// Every material the tables declare, read once: each blend (blends.json), then each material
// (materials.json: a blend and its inclusions), their minerals' looks from looks.json.
class Catalogue
{
public:
	struct Entry
	{
		std::string id, name;
		std::string rock; // what it's in: itself, for a blend
		std::string kind; // the blend's kind (rock, soil, glass...), or "ore" for one of materials.json
		Material material;
	};

	// From assets/matter. Throws err (look::errors) for a table it can't read or a name it doesn't know.
	static Catalogue load(const std::string &dir);

	const std::vector<Entry> &entries() const { return entries_; }
	const Entry *find(const std::string &id) const;
	/*
		A material as the tables and the lab write it: { id, name, rock, inclusions } takes the rock's
		matrix, grain and fabric; { matrix: { mineral: share }, grain, fabric } gives its own. Throws err
		(look::errors::BadMaterial, expected) naming what's wrong.
	*/
	Material read(const Json::Value &def, const std::string &where) const;
	// An entry written whole (its matrix spelled out), as read() reads it
	Json::Value write(const Entry &entry) const;
	// The painter's style the tables keep (looks.json "style"), tuned in the lab
	const Style &style() const { return style_; }

	// A substance as it's seen: its colour and density with its look, if looks.json has one
	std::optional<Mineral> mineral(const std::string &substance) const;
	// Every substance that has a look, by id
	const std::vector<std::string> &minerals() const { return mineral_ids_; }

private:
	std::vector<Entry> entries_;
	std::vector<std::string> mineral_ids_;
	std::vector<Mineral> minerals_;
	std::vector<Entry> rocks_;
	Style style_;
};

// The style as looks.json keeps it, and back
Style styleOf(const Json::Value &json);
Json::Value write(const Style &style);

/*
	Every entry of the catalogue painted as a block's texture (block()), into dir as texture(id): what
	terraverse --bake-materials does at staging. Throws err (look::errors::CantWrite) if a file can't be written.
*/
void bake(const Catalogue &catalogue, const std::string &dir);
std::string texture(const std::string &id);

// Names as the tables write them, for whoever reads or writes them (the lab)
const char *name(Lustre lustre);
const char *name(Habit habit);
const char *name(Fabric fabric);
std::optional<Lustre> lustreOf(const std::string &name);
std::optional<Habit> habitOf(const std::string &name);
std::optional<Fabric> fabricOf(const std::string &name);

} // namespace look
