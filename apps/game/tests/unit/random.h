// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Random numbers in a range for a test, from doctest's seed (--rand-seed), so a failure can be run again.
#pragma once

#include "library/vendors/doctest/doctest.h"
#include <random>

template <typename T>
class RandomFloats
{
public:
	RandomFloats(T low, T high) : m_rng(doctest::getContextOptions()->rand_seed), m_dist(low, high) { next(); }
	T get() const { return m_now; }
	void next() { m_now = m_dist(m_rng); }

private:
	std::mt19937 m_rng;
	std::uniform_real_distribution<T> m_dist;
	T m_now = 0;
};
