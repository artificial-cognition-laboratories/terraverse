// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/genes/quadruped.h"
#include "library/universe/entities/fauna/faunagen/src/plan/plan.h"

namespace fauna {

const std::vector<GeneSpec> &quadrupedGenes()
{
	// clang-format off
	static const std::vector<GeneSpec> genes = {
		{ "shoulder",   "Shoulder height", "size", 0.015f, 8.0f,  "m",   "its height at the shoulder (a giant's, sprint 195)" },
		{ "build",      "Build",           "body", 0.0f,   1.0f,  "",    "slender .. stocky" },
		{ "legs",       "Legs",            "legs", 0.3f,   0.75f, "",    "its legs' length, of its height" },
		{ "length",     "Torso length",    "body", 0.7f,   3.2f,  "",    "its torso's length, of its height" },
		{ "stance",     "Stance",          "legs", 0.0f,   1.0f,  "",    "on its soles .. its toes .. its hooves" },
		{ "slope",      "Back slope",      "body", -0.25f, 0.3f,  "",    "hips higher .. lower than its shoulders" },
		{ "flex",       "Spine flex",      "body", 0.0f,   1.0f,  "",    "a stiff spine .. one that bends at a gallop" },
		{ "neck",       "Neck length",     "head", 0.05f,  1.1f,  "",    "its neck's length, of its height" },
		{ "neck_set",   "Neck set",        "head", -0.2f,  1.3f,  "rad", "its neck held level .. upright" },
		{ "head",       "Head length",     "head", 0.15f,  0.85f,  "",    "its head's length, of its height" },
		{ "snout",      "Snout",           "head", 0.15f,  0.8f,  "",    "of its head, the snout" },
		{ "ears",       "Ear length",      "head", 0.0f,   0.7f,  "",    "its ears' length, of its head's (none, a reptile's)" },
		{ "ear_set",    "Ear set",         "head", 0.0f,   1.5f,  "rad", "ears out sideways .. straight up" },
		{ "tail",       "Tail length",     "tail", 0.0f,   2.5f,  "",    "its tail's length, of its torso's" },
		{ "tail_girth", "Tail girth",      "tail", 0.01f,  0.4f, "",    "its tail's thickness at the root, of its height" },
		{ "paws",       "Foot length",     "legs", 0.04f,  0.4f,  "",    "a foot's length, of its leg's" },
		{ "sprawl",     "Sprawl",          "legs", 0.0f,   1.0f,  "",    "legs under it .. out to its sides" },
		{ "horns",      "Horn length",     "horns", 0.0f,  3.0f,  "",    "none .. its horns' length, of its head's" },
		{ "horn_curve", "Horn curve",      "horns", -1.0f, 4.5f,  "rad", "curving forward .. curling back round" },
		{ "horn_spread","Horn spread",     "horns", 0.0f,  1.5f,  "rad", "rising together .. out to its sides" },
		{ "horn_set",   "Horn set",        "horns", 0.0f,  1.6f,  "rad", "rising straight up .. swept back" },
		{ "antlers",    "Antlers",         "horns", 0.0f,  1.0f,  "",    "a smooth horn .. a branching antler" },
		{ "tusks",      "Tusk length",     "horns", 0.0f,  2.5f,  "",    "none .. its tusks' length, of its head's" },
		{ "tusk_curve", "Tusk curve",      "horns", -0.5f, 3.0f,  "rad", "straight .. curling up and round" },
		{ "trunk",      "Trunk",           "head",  0.0f,  2.0f,  "",    "none .. its trunk's length, of its head's" },
		{ "shag",       "Shag",            "coat",  0.0f,  1.0f,  "",    "smooth .. fur standing out, in tufts" },
		{ "frost",      "Frost",           "coat",  0.0f,  1.0f,  "",    "bare .. caked in snow and ice on top" },
	};
	// clang-format on
	return genes;
}

namespace {
// its horns' genes, in Q's order from Horns (none: no horns)
struct Horned
{
	float length = 0, curve = 0, spread = 0, set = 0, antlers = 0;
};

// Tusks, a trunk and what covers it (sprint 195): none for most.
struct Extra
{
	float tusks = 0, tusk_curve = 0, trunk = 0, shag = 0, frost = 0;
};

Creature q(std::vector<float> genes, Coat coat, Horned h = {}, Extra x = {})
{
	genes.insert(genes.end(), { h.length, h.curve, h.spread, h.set, h.antlers });
	genes.insert(genes.end(), { x.tusks, x.tusk_curve, x.trunk, x.shag, x.frost });
	return Creature{ Plan::Quadruped, std::move(genes), coat };
}
} // namespace

const std::vector<Preset> &quadrupedPresets()
{
	// clang-format off
	//              shoulder build legs  length stance slope  flex  neck  neck_set head  snout ears  ear_set tail  t_girth paws  sprawl
	static const std::vector<Preset> presets = {
		{ "deer",  q({ 1.0f,  0.15f, 0.58f, 1.05f, 1.0f,  -0.05f, 0.3f, 0.55f, 0.85f, 0.32f, 0.5f,  0.38f, 0.9f,  0.12f, 0.03f, 0.08f, 0.0f },
		             { 0x8a5a35, 0xe6d6bc, 0x6e4a2e, 0x7c5232, 0x2a2420 }, { 1.3f, 0.7f, 0.6f, 0.8f, 0.7f }) },
		{ "elk",   q({ 1.5f,  0.5f,  0.6f,  1.1f,  1.0f,  -0.05f, 0.25f, 0.55f, 0.8f, 0.4f,  0.55f, 0.3f,  0.9f,  0.1f,  0.03f, 0.07f, 0.0f },
		             { 0x6a4a30, 0xc8b490, 0x4a3424, 0x5a3c26, 0x2a2420 }, { 2.2f, 1.0f, 0.9f, 1.0f, 1.0f }) },
		{ "cow",   q({ 1.4f,  0.9f,  0.44f, 1.3f,  1.0f,  0.0f,   0.1f, 0.35f, 0.4f,  0.4f,  0.5f,  0.25f, 0.2f,  0.6f,  0.03f, 0.06f, 0.0f },
		             { 0x6a4430, 0xd8ccb8, 0x5a3a28, 0xe8e0d0, 0x2a2420 }, { 0.6f, 0.8f, 1.2f, 0.3f, 0.0f }) },
		{ "sheep", q({ 0.75f, 0.95f, 0.45f, 1.2f,  1.0f,  0.0f,   0.1f, 0.3f,  0.6f,  0.38f, 0.5f,  0.3f,  0.2f,  0.15f, 0.05f, 0.06f, 0.0f },
		             { 0xe8e2d4, 0xd8d0c0, 0x3a3430, 0x3a3430, 0x2a2420 }) },
		{ "goat",  q({ 0.75f, 0.35f, 0.55f, 1.1f,  1.0f,  -0.03f, 0.3f, 0.45f, 0.8f,  0.35f, 0.5f,  0.3f,  0.5f,  0.12f, 0.03f, 0.07f, 0.0f },
		             { 0xa89a86, 0xd8ccb8, 0x8a7c6a, 0x9a8c78, 0x2a2420 }, { 1.2f, 1.4f, 0.3f, 0.9f, 0.0f }) },
		{ "ibex",  q({ 0.9f,  0.55f, 0.55f, 1.1f,  1.0f,  -0.03f, 0.35f, 0.45f, 0.8f, 0.35f, 0.5f,  0.25f, 0.5f,  0.1f,  0.03f, 0.07f, 0.0f },
		             { 0x7a6a52, 0xc8b898, 0x4a3e30, 0x6a5a44, 0x2a2420 }, { 2.6f, 2.2f, 0.25f, 1.0f, 0.0f }) },
		{ "pig",   q({ 0.7f,  1.0f,  0.38f, 1.35f, 0.85f, 0.05f,  0.2f, 0.12f, 0.1f,  0.45f, 0.55f, 0.3f,  0.6f,  0.15f, 0.02f, 0.08f, 0.0f },
		             { 0xd8a090, 0xe0b0a0, 0xd09888, 0xd8a090, 0x8a6a5a }) },
		{ "rabbit", q({ 0.2f, 0.55f, 0.5f,  1.2f,  0.3f,  -0.2f,  0.8f, 0.15f, 0.6f,  0.5f,  0.3f,  0.7f,  1.4f,  0.1f,  0.1f,  0.35f, 0.0f },
		             { 0x8a7a64, 0xe0d6c4, 0x7a6a54, 0x8a7a64, 0x6a5a48 }) },
		{ "fox",   q({ 0.4f,  0.2f,  0.55f, 1.3f,  0.55f, 0.0f,   0.7f, 0.35f, 0.5f,  0.4f,  0.6f,  0.45f, 1.3f,  1.1f,  0.12f, 0.16f, 0.0f },
		             { 0xc0602a, 0xf0e6d8, 0x2a2220, 0xc0602a, 0x2a2220 }) },
		{ "squirrel", q({ 0.11f, 0.4f, 0.45f, 1.5f, 0.3f, -0.15f, 0.9f, 0.2f,  0.6f,  0.5f,  0.4f,  0.3f,  1.3f,  1.5f,  0.25f,  0.3f,  0.0f },
		             { 0x8a4a2a, 0xe0d0b8, 0x7a4024, 0x8a4a2a, 0x5a3420 }) },
		{ "camel", q({ 1.9f,  0.45f, 0.68f, 1.2f,  0.5f,  0.0f,   0.1f, 0.9f,  0.6f,  0.3f,  0.5f,  0.2f,  0.3f,  0.3f,  0.03f, 0.25f, 0.0f },
		             { 0xc49a64, 0xd8b480, 0xb08a58, 0xc49a64, 0x6a5038 }) },
		{ "tortoise", q({ 0.3f, 1.0f, 0.3f, 1.2f,  0.0f,  0.0f,   0.0f, 0.4f,  0.2f,  0.3f,  0.3f,  0.0f,  0.0f,  0.1f,  0.1f,  0.2f,  0.6f },
		             { 0x5a5a3a, 0xb8a878, 0x7a7458, 0x7a7458, 0x5a5440 }) },
		{ "frog",  q({ 0.05f, 0.8f,  0.5f,  0.9f,  0.0f,  -0.1f,  0.2f, 0.05f, 0.3f,  0.5f,  0.3f,  0.0f,  0.0f,  0.0f,  0.01f, 0.4f,  0.8f },
		             { 0x4a7a3a, 0xd8d0a0, 0x3e6a30, 0x4a7a3a, 0x3e6a30 }) },
		{ "boar",  q({ 0.8f,  0.85f, 0.42f, 1.3f,  0.85f, 0.1f,   0.2f, 0.15f, 0.15f, 0.45f, 0.55f, 0.25f, 0.7f,  0.2f,  0.02f, 0.08f, 0.0f },
		             { 0x4a3d33, 0x6a5a4c, 0x3a302a, 0x4f4238, 0x1e1a18 }) },
		{ "wolf",  q({ 0.8f,  0.4f,  0.54f, 1.25f, 0.5f,  0.02f,  0.7f, 0.4f,  0.5f,  0.33f, 0.5f,  0.3f,  1.25f, 0.45f, 0.05f, 0.16f, 0.0f },
		             { 0x7d7a73, 0xd8d2c4, 0xa8a196, 0x8f8a82, 0x3a3632 }) },
		{ "bear",  q({ 1.1f,  1.0f,  0.5f,  1.2f,  0.0f,  0.04f,  0.35f, 0.3f, 0.4f,  0.3f,  0.35f, 0.18f, 0.6f,  0.05f, 0.04f, 0.3f, 0.0f },
		             { 0x5a3e2a, 0x4e3524, 0x3e2a1e, 0x6a4a32, 0x2a1e16 }) },
		{ "horse", q({ 1.6f,  0.5f,  0.6f,  1.0f,  1.0f,  0.0f,   0.1f, 0.62f, 0.9f,  0.38f, 0.6f,  0.14f, 1.3f,  0.6f,  0.05f, 0.06f, 0.0f },
		             { 0x7a4a2a, 0x8a5a3a, 0x3a2a20, 0x6e4426, 0x2a2420 }) },
		{ "lizard",    q({ 0.1f,  0.45f, 0.5f,  2.6f,  0.0f,  0.0f,   0.3f, 0.4f,  0.1f,  0.6f,  0.55f, 0.0f,  0.0f,  2.0f,  0.3f,  0.35f, 1.0f },
		               { 0x5e7a3c, 0xc4c48c, 0x4e6630, 0x5e7a3c, 0x3a4628 }) },
		{ "crocodile", q({ 0.35f, 0.85f, 0.42f, 3.0f,  0.0f,  0.02f,  0.2f, 0.25f, 0.0f,  0.8f,  0.72f, 0.0f,  0.0f,  1.7f,  0.35f, 0.3f,  0.75f },
		               { 0x4a5638, 0xb8b088, 0x3e4a30, 0x4a5638, 0x2e3624 }) },
		{ "newt",      q({ 0.02f, 0.35f, 0.55f, 3.0f,  0.0f,  0.0f,   0.4f, 0.3f,  0.0f,  0.55f, 0.4f,  0.0f,  0.0f,  1.6f,  0.25f, 0.3f,  1.0f },
		               { 0x5a4630, 0xe0802a, 0x5a4630, 0x5a4630, 0x5a4630 }) },
		// the cold's (sprint 195): an armoured mammoth-beast that charges; its feet the colour of its tusks
		{ "tuskbreaker", q({ 4.5f, 1.0f, 0.5f, 1.15f, 0.0f, 0.12f, 0.1f, 0.15f, 0.2f, 0.42f, 0.45f, 0.25f, 0.2f, 0.12f, 0.04f, 0.12f, 0.0f },
		               { 0x5a4434, 0x6e5644, 0x4a382c, 0x5e4838, 0xe8dcc0 }, {}, { 1.8f, 1.1f, 1.4f, 0.75f, 0.4f }) },
		// a white bear of the ice
		{ "ice_bear", q({ 1.4f, 1.0f, 0.5f, 1.3f, 0.0f, 0.02f, 0.35f, 0.4f, 0.4f, 0.32f, 0.4f, 0.15f, 0.6f, 0.05f, 0.04f, 0.3f, 0.0f },
		               { 0xe4e2da, 0xd8d4c8, 0xd0ccc0, 0xe8e6de, 0x2a2826 }, {}, { 0.0f, 0.0f, 0.0f, 0.45f, 0.3f }) },
	};
	// clang-format on
	return presets;
}

} // namespace fauna
