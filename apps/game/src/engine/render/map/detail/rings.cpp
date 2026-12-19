// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/render/map/detail/rings.h"
#include <algorithm>

namespace detail {

Rings::Rings(Sight sight) : m_sight(sight)
{
}

void Rings::see(Sight sight)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_sight = sight;
}

u8 Rings::make(v3s16 p, float d)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	auto it = m_made.find(p);
	const u8 detail = it == m_made.end() ? at(d) : held(d, it->second);
	m_made[p] = detail;
	return detail;
}

u8 Rings::wanted(v3s16 p, float d) const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	auto it = m_made.find(p);
	return it == m_made.end() ? at(d) : held(d, it->second);
}

void Rings::forget(v3s16 p)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_made.erase(p);
}

u8 Rings::at(float d) const
{
	// Sixteenths to the near world's edge, and the far view's smooth land from there (17 Dec 2026): the coarser rings
	// between (eighths .. whole nodes) stood as terraces in the middle distance, where sixteenths already read as
	// smooth ground. (The rule's still here, d and the sight, should a coarser ring come back.)
	(void)d;
	return 1;
}

u8 Rings::held(float d, u8 was) const
{
	// kept while it's the detail somewhere within the margin (details rise with distance)
	if (at(d * (1 - MARGIN)) <= was && was <= at(d * (1 + MARGIN)))
		return was;
	return at(d);
}

} // namespace detail
