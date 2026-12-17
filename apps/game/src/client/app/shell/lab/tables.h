// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/terra/terragen/src/spec/tuning.gen.h"

/*
	Each library's generated tuning (its tuning.gen.h), named as Knobs reads
	one: a lab's knobs are Knobs<its table>.
*/
namespace lab {

struct TerragenTable
{
	using Tuning = terragen::tuning::Tuning;
	static constexpr const auto &KNOBS = terragen::tuning::KNOBS;
	static constexpr const auto &GROUPS = terragen::tuning::GROUPS;
	static constexpr const auto &TIER_NAMES = terragen::tuning::TIER_NAMES;
};

} // namespace lab
