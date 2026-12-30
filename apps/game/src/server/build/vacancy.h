// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstddef>

namespace server {

// How long nobody has been in a world: what stops one that was opened for whoever is in it
// (--close-when-empty) once they've all gone.
class Vacancy
{
public:
	struct Opts {
		float limit = 0; // seconds
	};
	explicit Vacancy(Opts o) : m_limit(o.limit) {}

	// `dtime` seconds passed with `players` in it. Whether it has stood empty as long as it may.
	[[nodiscard]] bool step(float dtime, size_t players)
	{
		m_empty = players > 0 ? 0 : m_empty + dtime;
		return m_empty >= m_limit;
	}

private:
	const float m_limit;
	float m_empty = 0;
};

} // namespace server
