// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/fixed/fixed.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

/*
	The gene space: what a lineage is that climate never changes. Each gene
	has its range and its word (GENES), so the wiki lists them without
	knowing them; the presets are corners of the space, and a world's
	lineages are drawn round them.
*/
namespace flora {

using terragen::fix;
using terragen::HALF;
using terragen::ONE;
using terragen::ratio;

/*
	A plant's genes: every way one plant differs from another, as numbers.
	A tree is a tall woody one, a bush a short woody one, a grass a short
	green one with strap leaves from its foot; a monstera a green one with
	few great split leaves on long stalks. Nothing in the generator knows
	those names: they're corners of this space (the presets, genes/presets.cpp).
	Each gene has its range and its word (GENES), so the wiki lists them
	without knowing them either.
*/
enum class Gene : uint8_t
{
	// the stems
	Woody,      // 0 green and soft .. 1 wood
	Fleshy,     // 0 .. 1 swollen with water (a cactus's stem)
	Height,     // blocks, where it does best
	Low,        // and where it barely grows, of that
	Stems,      // from its foot
	Splay,      // how far they lean out from each other, radians
	Girth,      // a stem's radius at its foot, of the plant's height
	Taper,      // 0 as thick at its top .. 1 to a point
	Upright,    // −1 its stems arch over .. 1 they hold straight up
	Wander,     // how much they kink as they go, 0..1
	// how it branches
	Levels,     // of branching off the stems: 0 none
	Angle,      // a branch's off its parent, radians
	PerNode,    // branches at a node
	Spiral,     // the turn from one node to the next, of a full turn (0.5 alternate, 0.38 the golden spiral)
	Internode,  // the gap between nodes, of the axis
	Reach,      // a branch's length, of its parent's
	Crown,      // −1 its low branches longest (a cone) .. 1 its high ones (an umbrella)
	Bare,       // of the stem, from its foot, with nothing on it
	Rise,       // how branches turn up (or, under 0, down) as they go
	// leaves
	Leafy,      // of each axis, from its tip, that bears leaves
	Leaves,     // at a node
	Size,       // a leaf's length, blocks (stalk not counted)
	Stalk,      // its stalk's, of that
	Width,      // its blade's, of its length
	Widest,     // where along it that is, 0 its base .. 1 its tip
	Point,      // how it closes to its tip: under 1 sharp, over 1 blunt
	Heart,      // lobes back past its stalk, 0..1
	Teeth,      // its edge's, 0..1
	Lobes,      // how many on each side
	Cut,        // how deep they go, of its half-width
	Splits,     // slits in from its edge, 0..1 (a monstera's)
	Holes,      // windows in it, 0..1
	Compound,   // 0 one blade, 1 feathered (leaflets in rows), 2 a fan (leaflets from one point)
	Leaflets,   // how many
	Spread,     // a leaf's angle off its axis, radians
	Droop,      // how far it bends down along its length
	Curl,       // its sides cupped up (over 0) or rolled down
	Thick,      // voxels deep
	Variegate,  // of it in its second colour (a pale vein, stripes)
	Terminal,   // a crowning cluster of leaves at each tip, 0..1 of a node's
	// flowers
	Bloom,      // how freely it flowers, 0..1
	Head,       // a flower's size, blocks
	Raised,     // held up on a stalk over the leaves, blocks
	// fruit (sprint 140): any plant may bear it; a berry bush is a shrub that does, a cereal a grass
	Fruit,      // how freely it bears, 0..1: of its tips, the share with fruit
	Berry,      // a fruit's size, blocks
	Hang,       // −1 hanging under its tip (a berry, an apple) .. 1 held up over it (a grain's head)
	// a grass's head (sprint 170): a sward's, drawn on its fertile stems
	Spike,      // 0 an open spray of hanging spikelets (an oat's) .. 1 one dense spike (a wheat's)
	Awns,       // bristles off its grains, of the head's length (a barley's long ones)
	// its foot (sprint 173): a trunk thicker where it stands, and roots above the ground
	Flare,      // how much thicker its stems are at the foot, of their girth there (0 none)
	FlareUp,    // how far up the flare reaches, of the stem
	Roots,      // roots off its stem above the ground, out to it (buttresses, props, stilts): 0 none
	RootReach,  // how far past the stem's side they meet the ground, of its height
	RootRise,   // how far up the stem they leave it, of its height (low: buttresses; high: stilts)
	RootGirth,  // a root's radius where it leaves the stem, of the stem's there
	// the fruit's form (sprint 173: fruit/fruit.h), each fruit of a bunch the same
	FruitLong,  // its length, of its width: under 1 squat, over 1 long
	FruitPear,  // where it's widest: −1 by its stalk .. 1 at its far end (0 its middle)
	FruitFlat,  // how flat it's pressed across: 0 round .. a pod's
	FruitCurve, // how it curves along its length (a chilli's, a banana's)
	FruitRibs,  // ribs round it (a pumpkin's, a star fruit's): 0 none
	Bunch,      // fruits to a bunch: 1 alone, more a cluster on a stalk of its own (grapes, currants)
	FruitStalk, // its stalk, of its width
	FruitCap,   // the ring of sepals at its stalk end (a strawberry's, a tomato's), of its width
	FruitBlush, // how much of it, from its far end, is blushed deeper
	Bear,       // where it's borne: 0 at its tips, 1 along its twigs, 2 on its old wood
	Count,
};
struct GeneInfo
{
	const char *id, *label, *group;
	fix lo, hi;
	fix usual; // where a preset says nothing
	bool whole; // counted, not measured
};
extern const GeneInfo GENES[(int)Gene::Count];
using Genome = std::array<fix, (int)Gene::Count>;

// No single plant: a cover on the ground (moss, turf, lichen). Its own small generator.
struct Cover
{
	bool on = false;
	fix tufted = 0;  // 0 a smooth cushion .. 1 separate blades
	fix flowers = 0; // of its blades, the share that flower
};

// A lineage's colours: what climate only shades.
struct Colours
{
	uint32_t bark, leaf, vein, bloom, autumn, fruit; // 0xRRGGBB
};

// The kinds a lineage starts from (it's then its own). See genes/presets.cpp.
struct Preset
{
	const char *id, *label, *group;
};
extern const std::vector<Preset> &presets();
// The genes a preset sets, and between what (the rest are each gene's usual). Throws std::out_of_range for no such preset.
struct GeneRange
{
	Gene gene;
	fix lo, hi;
};
std::vector<GeneRange> ranges(int preset);

struct Lineage
{
	uint32_t seed;
	std::string name; // its own, made of the world's syllables
	int preset;
	Genome genes;
	Cover cover;
	fix cold, dry;  // the least warmth and water it lives on (Strategy's)
	fix shade;      // the least light
	fix sodden;     // the most water: past it, it rots (over 1: never)
	bool stores;    // it keeps water: a drought doesn't stunt it
	bool evergreen; // it keeps its leaves whatever the year does
	bool wet_feet = false; // it lives only where its roots stand in water: a bank (a reed's, sprint 170)
	Colours colours;
	// where it lives (sprint 140): its home, a point on the planet (a unit vector), and how far round it it's found
	// (the same units: a chord); a descendant's home is near its parent's
	std::array<fix, 3> home;
	fix range;
	int parent = -1; // the lineage it descends from (−1: a founder, drawn from its preset)
};
/*
	A world's lineages: one of each preset first, so every site has a taker; then founders drawn round the presets
	(a few of each, homed anywhere); then the rest, each descended from one before it, a few of its genes changed and
	its home near its parent's, so the plants change little by little across the land, and each continent's are its own.
*/
std::vector<Lineage> lineages(uint32_t seed, int count);
// One lineage of a preset (an index of presets()), drawn inside its ranges as `seed` rolls: never blended toward
// another, nor strayed past them (the floragen lab's start, sprint 173). Throws std::out_of_range for no such preset.
Lineage sampled(int preset, uint32_t seed);

} // namespace flora
