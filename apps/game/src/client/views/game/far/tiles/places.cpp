// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/places.h"

namespace far {

const Places::Place &Places::of(const Key &key) const
{
	auto it = m_places.find(key);
	if (it != m_places.end())
		return it->second;
	// (a long journey's worth, then started again)
	if (m_places.size() > 1 << 18)
		m_places.clear();
	return m_places.emplace(key, Place{ m_tiling.middle(key.tile()), m_tiling.diagonal(key.tile()) / 2 }).first->second;
}

} // namespace far
