// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstddef>
#include <cstdint>

namespace fauna {

// The gaits, each a row of gait.h's table; a rig lists the ones it moves in (Rig::gaits).
enum class Gait : uint8_t
{
	Walk,
	Trot,
	Canter,
	Gallop,
	Run, // two legs: a walk's sequence, each foot down less than half the cycle
	Hop, // two legs together
	Count,
};
constexpr size_t GAITS = size_t(Gait::Count);

} // namespace fauna
