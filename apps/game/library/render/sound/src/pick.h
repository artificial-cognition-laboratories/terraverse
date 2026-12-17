// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/sound/src/catalogue.h"
#include "library/render/sound/src/voice.h"
#include <cstdint>
#include <map>
#include <random>

namespace sound {

// Which of a set's grains plays next, and how: any but the one it played last, a touch higher or lower and louder
// or softer each time, so twelve takes of a step never sound like twelve, and a walk never stutters on one.
class Picker
{
public:
	struct Opts
	{
		std::uint32_t seed; // the same seed, the same picks
	};
	explicit Picker(Opts o);

	const Grain &next(const Set &set);
	// This play's own small difference: pitch within 3%, gain within 2 dB, as no two real steps are alike.
	Voice vary();

private:
	std::minstd_rand m_random;
	std::map<const Set *, std::size_t> m_last;
};

} // namespace sound
