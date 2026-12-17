// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/effects/src/def.h"
#include <algorithm>
#include <array>
#include <memory>
#include <vector>

/*
	An effect made ready to step: its definition, and each emitter's curves sampled into tables a voxel's age
	indexes, so the hot loop never walks a curve's keys.
*/
namespace effects {

inline constexpr size_t SAMPLES = 32; // across a voxel's life

struct BakedEmitter
{
	std::array<float, SAMPLES> grow;
	std::array<float, SAMPLES> emission;
	std::array<v3f, SAMPLES> colour;
};

struct Baked
{
	EffectDef def;
	std::array<float, SAMPLES> light; // its light's intensity across its life
	std::vector<BakedEmitter> emitters; // one each of def.emitters
};

// What's played: shared, so an effect replaced (a lab's edit) is kept till what it threw is gone
using Def = std::shared_ptr<const Baked>;

Def bake(EffectDef def);
// Index of a table at t (0..1)
inline float at(const std::array<float, SAMPLES> &table, float t)
{
	const float i = std::min(std::max(t, 0.f), 1.f) * (SAMPLES - 1);
	return table[(size_t)(i + 0.5f)];
}

} // namespace effects
