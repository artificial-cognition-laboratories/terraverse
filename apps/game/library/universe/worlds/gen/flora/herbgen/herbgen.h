// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <cstdint>
#include <string>
#include <vector>

/*
	herbgen (README.md): the small plants of the quarter grid drawn from their genes. A herb is plain data (what
	it grows like, its leaves, flowers, ears, fruit, roots or cap, its colours); its stages come from what it has
	(a cereal heads and ripens, a root crop shows its shoulder); each stage is painted as one pixel sprite, as
	wide as it stands (standOf) and whole quarters tall, every sprite at the same grain (PIXELS a quarter). Pure: the same herb
	paints the same pixels on any machine. The engine draws the sprites as the crop table's (bake()).
*/
namespace herbgen {

// Pixels across a quarter of a block: every sprite's grain, so a reed and a violet are drawn alike
constexpr int PIXELS = 16;

enum class Habit : uint8_t { Grass, Reed, Cereal, Rosette, Upright, Bush, Fern, Vine, Trailer, Mushroom, Moss, Lichen, Pad, Sapling, Cactus, Sward };
enum class Leaf : uint8_t { Blade, Oval, Round, Heart, Lobed, Needle, Frond, Compound, Broad };
enum class Bloom : uint8_t { None, Disc, Cup, Spike, Ball, Bell, Star, Puff, Head };
enum class Ear : uint8_t { None, Ear, Awned, Panicle, Plume, Cattail };
enum class Fruit : uint8_t { None, Berry, Pod, Gourd, Long, Cob, Round };
enum class Root : uint8_t { None, Taper, Globe, Tuber, Bulb };
enum class Cap : uint8_t { Dome, Flat, Funnel, Ball, Cone };
enum class Phase : uint8_t { Sprout, Leafy, Bud, Flower, Fruit, Ripe, Grown };

// A herb's genes, and what the game makes of it (`game`: the crop table's own fields, kept as written)
struct Herb
{
	std::string id, name;
	Habit habit = Habit::Grass;
	int width = 1;   // spots across: 1, 2 or 4 (a quarter, half or whole block)
	int height = 2;  // quarters tall, grown
	int variant = 0; // another individual of the same genes
	Leaf leaf = Leaf::Blade;
	float leaves = 0.5f, leafSize = 0.5f, spread = 0.6f, droop = 0.3f;
	uint32_t green = 0x5a8a3a, dry = 0xc8a850, stem = 0x4a7030;
	Bloom bloom = Bloom::None;
	uint32_t petal = 0xffffff, eye = 0xf0c020;
	float bloomSize = 0.5f, blooms = 0.5f;
	Ear ear = Ear::None;
	uint32_t grain = 0xd8b860;
	Fruit fruit = Fruit::None;
	uint32_t fruitColour = 0xc03020;
	float fruitSize = 0.5f, fruits = 0.5f;
	Root root = Root::None;
	uint32_t rootColour = 0xe07020;
	Cap cap = Cap::Dome;
	uint32_t capColour = 0xb04020, spots = 0; // spots 0: none
	Json::Value game = Json::objectValue;
};

// One stage of its life: what it's doing, how tall its sprite is (quarters), how much of its grown size it's reached
struct Stage
{
	Phase phase = Phase::Grown;
	int height = 1;
	float grow = 1;
};
std::vector<Stage> stages(const Herb &h);

// How it stands, by its habit: how many quarters its sprite is drawn across (its cell's, and one more where its leaves
// fall over its neighbours': grasses, ferns, rosettes), and how far its sprites lean out from its foot, degrees (three
// of them, opening as a tuft does and seen from above; 0: two upright, crossed)
struct Stand
{
	int across = 1;
	int splay = 0;
};
Stand standOf(const Herb &h);

// RGBA, rows from the top
struct Image
{
	int width = 0, height = 0;
	std::vector<uint8_t> rgba;
};
Image paint(const Herb &h, const Stage &s);
// It as a PNG file's bytes
std::string png(const Image &image);
// Its produce, or its seed, as an inventory picture (16 × 16)
enum class Icon : uint8_t { Produce, Seed };
Image icon(const Herb &h, Icon which);

// The genes as a table: each one's name, what kind of value, its range or choices (the lab's panel, the JSON's keys)
struct Gene
{
	enum class Kind : uint8_t { Number, Whole, Colour, Choice } kind;
	const char *id, *label;
	float lo = 0, hi = 1;
	std::vector<const char *> choices = {};
};
const std::vector<Gene> &genes();
const char *phaseName(Phase p);

// herbs.json: { herbs: [ … ] }, each written with only what differs from a herb's defaults. Throws an err::Error
// naming the herb and field for one it can't read.
std::vector<Herb> read(const Json::Value &table);
Herb readHerb(const Json::Value &v);
Json::Value write(const Herb &h);
// Every gene of a herb, defaults and all (what a lab shows for a gene herbs.json leaves out)
Json::Value writeAll(const Herb &h);

// What the game draws: each stage's sprite and each item's picture (file name → image), and the crop table's
// plants, nodes and items made from the herbs over what `crops` (crops.json) has. Throws for a herb the game can't use.
struct Baked
{
	std::vector<std::pair<std::string, Image>> images;
	Json::Value crops;
};
Baked bake(const std::vector<Herb> &herbs, const Json::Value &crops);

} // namespace herbgen
