// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/genes/biped.h"
#include "library/universe/entities/fauna/faunagen/src/plan/plan.h"

namespace fauna {

const std::vector<GeneSpec> &bipedGenes()
{
	// clang-format off
	static const std::vector<GeneSpec> genes = {
		{ "height", "Height",      "size", 0.4f,  24.0f, "m",   "standing straight (a giant many storeys tall, sprint 195)" },
		{ "build",  "Build",       "body", 0.0f,  1.0f,  "",    "slender .. heavy" },
		{ "gaunt",  "Gaunt",       "body", 0.0f,  1.0f,  "",    "fleshed .. bare bones" },
		{ "legs",   "Legs",        "legs", 0.38f, 0.56f, "",    "its legs' length, of its height" },
		{ "hunch",  "Hunch",       "body", 0.0f,  0.9f,  "rad", "its trunk upright .. bent forward" },
		{ "arms",   "Arms",        "arms", 0.3f,  0.7f,  "",    "its arms' length, of its height (a troll's to its knees)" },
		{ "reach",  "Arms held",   "arms", 0.0f,  1.0f,  "",    "hanging .. held out ahead of it" },
		{ "head",   "Head",        "head", 0.1f,  0.3f,  "",    "its head's height, of its height (an imp's, big)" },
		{ "neck",   "Neck length", "head", 0.02f, 0.09f, "",    "its neck's length, of its height" },
		{ "lurch",  "Lurch",       "legs", 0.0f,  1.0f,  "",    "walks steadily .. lurches, its head lolling" },
		{ "shag",   "Shag",        "coat", 0.0f,  1.0f,  "",    "smooth .. fur standing out, in tufts" },
		{ "frost",  "Frost",       "coat", 0.0f,  1.0f,  "",    "bare .. caked in snow and ice on top" },
	};
	// clang-format on
	return genes;
}

namespace {
// What covers it (sprint 195): none for most.
struct Surface
{
	float shag = 0, frost = 0;
};

Creature b(std::vector<float> genes, Coat coat, Surface s = {})
{
	genes.insert(genes.end(), { s.shag, s.frost });
	return Creature{ Plan::Biped, std::move(genes), coat };
}
} // namespace

const std::vector<Preset> &bipedPresets()
{
	// clang-format off
	//                  height build gaunt legs   hunch arms  reach head   neck   lurch
	// (coats: back, belly, legs, face, feet: rags, rags beneath, trousers, skin, what's on its feet)
	static const std::vector<Preset> presets = {
		{ "zombie",   b({ 1.75f, 0.55f, 0.25f, 0.47f, 0.35f, 0.44f, 0.8f, 0.13f, 0.05f, 0.85f },
		                { 0x5a4a3a, 0x6e5c48, 0x3e3a34, 0x8c8a78, 0x2e2a26 }) },
		{ "skeleton", b({ 1.85f, 0.2f, 1.0f, 0.49f, 0.1f, 0.46f, 0.1f, 0.13f, 0.06f, 0.2f },
		                { 0xd8d2bc, 0xc8c0a8, 0xd0c8b0, 0xe0dac6, 0xb8b09a }) },
		{ "ghoul",    b({ 1.45f, 0.15f, 0.6f, 0.44f, 0.8f, 0.52f, 0.35f, 0.14f, 0.07f, 0.35f },
		                { 0x6a6e66, 0x7a7e74, 0x5e6258, 0x8a907e, 0x4a4c44 }) },
		{ "brute",    b({ 2.4f, 1.0f, 0.1f, 0.44f, 0.5f, 0.52f, 0.2f, 0.11f, 0.03f, 0.4f },
		                { 0x4a4038, 0x5a4e44, 0x3a342e, 0x7a7466, 0x2a2622 }) },
		// the cold's (sprint 195): Delve's first enemies
		// a dead explorer in cracked ice: parka, frozen skin
		{ "frozen_thrall", b({ 1.8f, 0.5f, 0.3f, 0.47f, 0.3f, 0.44f, 0.7f, 0.13f, 0.05f, 0.7f },
		                { 0x4c5a68, 0x6a7480, 0x3a3f46, 0x9fb4c4, 0x2a2d32 }, { 0.0f, 0.75f }) },
		// a knee-high ice imp: a big head, long arms, skittering
		{ "rimeling", b({ 0.7f, 0.35f, 0.3f, 0.4f, 0.5f, 0.62f, 0.6f, 0.28f, 0.03f, 0.1f },
		                { 0x8fc4e8, 0xc8e6f8, 0x6aa0c8, 0xb4dcf4, 0x4a7ea8 }, { 0.0f, 0.5f }) },
		// shaggy, snow-caked, its arms to its knees
		{ "avalanche_troll", b({ 6.5f, 1.0f, 0.0f, 0.4f, 0.55f, 0.66f, 0.35f, 0.12f, 0.03f, 0.3f },
		                { 0x6e6a62, 0x8a8478, 0x5c5850, 0x7c8a8c, 0x3a3836 }, { 0.9f, 0.6f }) },
		// many storeys tall
		{ "frost_giant", b({ 22.0f, 0.8f, 0.0f, 0.5f, 0.15f, 0.5f, 0.15f, 0.12f, 0.05f, 0.15f },
		                { 0x5a6c80, 0x7a8ca0, 0x46505e, 0x9ab8cc, 0x30363e }, { 0.35f, 0.45f }) },
		// slow, all ice (a stand-in until bodies can be built of blocks)
		{ "glacier_golem", b({ 9.0f, 1.0f, 0.0f, 0.42f, 0.3f, 0.62f, 0.3f, 0.1f, 0.02f, 0.55f },
		                { 0x8cc4e4, 0xb4dcf0, 0x74acd0, 0xa0d0ec, 0x5c94bc }, { 0.0f, 1.0f }) },
		// the Warden (Delve's boss): upright and broad in ice-crusted plate, a red tabard, gold at its feet
		{ "ice_warden", b({ 4.5f, 0.9f, 0.0f, 0.46f, 0.05f, 0.5f, 0.2f, 0.12f, 0.04f, 0.0f },
		                { 0xc8e4f4, 0x9a2a2a, 0x6a4428, 0xd8c8b8, 0xd4a838 }, { 0.5f, 0.8f }) },
	};
	// clang-format on
	return presets;
}

} // namespace fauna
