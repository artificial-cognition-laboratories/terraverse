// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/sound/src/pick.h"
#include <cmath>

namespace sound {

Picker::Picker(Opts o) :
	m_random(o.seed)
{}

const Grain &Picker::next(const Set &set)
{
	const std::size_t count = set.grains.size();
	const auto last = m_last.find(&set);
	std::size_t i;
	if (count == 1 || last == m_last.end()) {
		i = std::uniform_int_distribution<std::size_t>(0, count - 1)(m_random);
	} else {
		// one of the others: a draw over count - 1, stepping past the last
		i = std::uniform_int_distribution<std::size_t>(0, count - 2)(m_random);
		if (i >= last->second)
			i++;
	}
	m_last[&set] = i;
	return set.grains[i];
}

Voice Picker::vary()
{
	std::uniform_real_distribution<float> unit(-1.0f, 1.0f);
	const float gain = std::pow(10.0f, 2.0f * unit(m_random) / 20.0f);
	const float pitch = 1.0f + 0.03f * unit(m_random);
	return {gain, pitch, 1.0f};
}

} // namespace sound
