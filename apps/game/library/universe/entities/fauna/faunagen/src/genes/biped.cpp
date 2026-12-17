// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/genes/biped.h"
#include "library/universe/entities/fauna/faunagen/src/plan/plan.h"

namespace fauna {

const std::vector<GeneSpec> &bipedGenes()
{
	// clang-format off
	static const std::vector<GeneSpec> genes = {
		{ "height", "Height",      "size", 0.8f,  2.6f,  "m",   "standing straight" },
		{ "build",  "Build",       "body", 0.0f,  1.0f,  "",    "slender .. heavy" },
		{ "gaunt",  "Gaunt",       "body", 0.0f,  1.0f,  "",    "fleshed .. bare bones" },
		{ "legs",   "Legs",        "legs", 0.38f, 0.56f, "",    "its legs' length, of its height" },
		{ "hunch",  "Hunch",       "body", 0.0f,  0.9f,  "rad", "its trunk upright .. bent forward" },
		{ "arms",   "Arms",        "arms", 0.3f,  0.55f, "",    "its arms' length, of its height" },
		{ "reach",  "Arms held",   "arms", 0.0f,  1.0f,  "",    "hanging .. held out ahead of it" },
		{ "head",   "Head",        "head", 0.1f,  0.18f, "",    "its head's height, of its height" },
		{ "neck",   "Neck length", "head", 0.02f, 0.09f, "",    "its neck's length, of its height" },
		{ "lurch",  "Lurch",       "legs", 0.0f,  1.0f,  "",    "walks steadily .. lurches, its head lolling" },
	};
	// clang-format on
	return genes;
}

namespace {
Creature b(std::vector<float> genes, Coat coat)
{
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
	};
	// clang-format on
	return presets;
}

} // namespace fauna
