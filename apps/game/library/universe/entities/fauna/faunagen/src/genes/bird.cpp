// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/genes/bird.h"
#include "library/universe/entities/fauna/faunagen/src/plan/plan.h"

namespace fauna {

const std::vector<GeneSpec> &birdGenes()
{
	// clang-format off
	static const std::vector<GeneSpec> genes = {
		{ "size",       "Body length",  "size", 0.06f,  6.0f,  "m",   "its body's length, rump to breast (a roc's, sprint 195)" },
		{ "build",      "Build",        "body", 0.0f,   1.0f,  "",    "slender .. plump" },
		{ "legs",       "Legs",         "legs", 0.4f,   2.2f,  "",    "its legs' length, hip to ankle, of its body's" },
		{ "posture",    "Posture",      "body", 0.0f,   1.2f,  "rad", "its body held level .. upright" },
		{ "neck",       "Neck length",  "head", 0.1f,   1.6f,  "",    "its neck's length, of its body's" },
		{ "neck_set",   "Neck set",     "head", 0.3f,   1.5f,  "rad", "its neck carried forward .. upright" },
		{ "neck_curve", "Neck curve",   "head", 0.0f,   1.0f,  "",    "its neck held straight .. drawn in" },
		{ "head",       "Head length",  "head", 0.25f,  0.7f,  "",    "its head's length, of its body's" },
		{ "beak",       "Beak length",  "head", 0.2f,   2.2f,  "",    "its beak's length, of its head's" },
		{ "beak_depth", "Beak depth",   "head", 0.3f,   1.2f,  "",    "a flat bill .. a deep cone" },
		{ "beak_curve", "Beak curve",   "head", -0.3f,  0.9f,  "rad", "turned up .. down" },
		{ "wings",      "Wings",        "wings", 0.6f,  1.4f,  "",    "folded, of its body's length" },
		{ "tail",       "Tail length",  "tail", 0.1f,   1.6f,  "",    "its tail's length, of its body's" },
		{ "tail_fan",   "Tail width",   "tail", 0.3f,   1.4f,  "",    "its tail's width, of its body's" },
		{ "tail_set",   "Tail set",     "tail", -0.6f,  0.9f,  "rad", "its tail carried down .. cocked up" },
		{ "toes",       "Toes",         "legs", 0.1f,   0.45f, "",    "its toes' length, of its body's" },
		{ "hops",       "Hops",         "legs", 0.0f,   1.0f,  "",    "walks and runs .. hops (past half)" },
		{ "head_bob",   "Head bob",     "head", 0.0f,   1.0f,  "",    "its head carried smoothly .. held, then thrust" },
	};
	// clang-format on
	return genes;
}

namespace {
Creature b(std::vector<float> genes, Coat coat)
{
	return Creature{ Plan::Bird, std::move(genes), coat };
}
} // namespace

const std::vector<Preset> &birdPresets()
{
	// clang-format off
	//                size   build legs  posture neck  n_set curve head  beak  depth b_curve wings tail  fan   t_set toes  hops  bob
	static const std::vector<Preset> presets = {
		{ "finch",   b({ 0.08f, 0.6f, 0.85f, 0.45f, 0.15f, 1.0f, 0.0f, 0.45f, 0.45f, 1.0f, 0.05f, 0.9f, 0.7f, 0.6f, 0.1f, 0.22f, 1.0f, 0.2f },
		               { 0x8a6a48, 0xd4b48a, 0x8a6a48, 0x9a5a3a, 0xb8a08a }) },
		{ "crow",    b({ 0.24f, 0.5f, 0.95f, 0.35f, 0.25f, 0.9f, 0.0f, 0.4f, 0.8f, 0.7f, 0.12f, 1.15f, 0.75f, 0.7f, -0.05f, 0.2f, 0.0f, 0.7f },
		               { 0x24242c, 0x2c2c34, 0x24242c, 0x202028, 0x18181c }) },
		{ "duck",    b({ 0.28f, 0.7f, 0.6f, 0.15f, 0.55f, 1.0f, 0.25f, 0.38f, 0.95f, 0.45f, -0.05f, 0.85f, 0.3f, 0.6f, 0.35f, 0.24f, 0.0f, 0.1f },
		               { 0x7a6e60, 0xb0a490, 0x7a6e60, 0x2e6a3e, 0xe8902e }) },
		{ "heron",   b({ 0.45f, 0.2f, 1.5f, 0.55f, 1.2f, 1.2f, 0.45f, 0.32f, 1.5f, 0.5f, 0.0f, 1.0f, 0.35f, 0.5f, -0.25f, 0.24f, 0.0f, 0.6f },
		               { 0x8c98a4, 0xdcdfe2, 0xb09a5a, 0xe4e6e8, 0xc8a848 }) },
		{ "owl",     b({ 0.3f, 0.9f, 0.7f, 1.0f, 0.1f, 1.2f, 0.0f, 0.55f, 0.3f, 1.0f, 0.6f, 1.1f, 0.45f, 0.8f, -0.2f, 0.2f, 0.0f, 0.1f },
		               { 0x8a7050, 0xd8c8a8, 0x8a7050, 0xc8b48c, 0x5a4a30 }) },
		{ "gull",    b({ 0.35f, 0.45f, 0.8f, 0.25f, 0.35f, 1.0f, 0.1f, 0.38f, 0.9f, 0.55f, 0.15f, 1.3f, 0.45f, 0.7f, 0.1f, 0.22f, 0.0f, 0.3f },
		               { 0xb8c0c8, 0xf0f2f4, 0xd8b060, 0xf0f2f4, 0xe0a040 }) },
		{ "eagle",   b({ 0.6f, 0.6f, 0.7f, 0.5f, 0.35f, 0.9f, 0.1f, 0.38f, 0.6f, 1.0f, 0.8f, 1.35f, 0.45f, 0.8f, -0.1f, 0.3f, 0.0f, 0.2f },
		               { 0x4a3424, 0x5a4030, 0x4a3424, 0xf0ece4, 0xe0b040 }) },
		// the cold's (sprint 195): a roc, big enough to carry a man off
		{ "roc",     b({ 4.5f, 0.6f, 0.6f, 0.45f, 0.35f, 0.9f, 0.1f, 0.4f, 0.65f, 1.0f, 0.75f, 1.4f, 0.5f, 0.8f, -0.1f, 0.3f, 0.0f, 0.2f },
		               { 0xc8d4e0, 0xf0f4f8, 0xc8d4e0, 0xe8eef4, 0x8a9aa8 }) },
		{ "chicken", b({ 0.3f, 0.75f, 1.0f, 0.45f, 0.45f, 1.25f, 0.2f, 0.38f, 0.4f, 0.8f, 0.2f, 0.7f, 0.55f, 0.8f, 0.75f, 0.24f, 0.0f, 1.0f },
		               { 0x9a5a2a, 0xb06a32, 0x9a5a2a, 0xa65a30, 0xd8b048 }) },
	};
	// clang-format on
	return presets;
}

} // namespace fauna
