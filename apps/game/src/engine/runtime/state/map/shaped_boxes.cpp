// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/state/map/shaped_boxes.h"

const std::optional<std::vector<aabb3f>> *ShapedBoxes::find(v3s16 p, u32 changes)
{
	if (changes != m_changes || m_kept.size() > MOST) {
		m_kept.clear();
		m_changes = changes;
	}
	const auto it = m_kept.find(p);
	return it == m_kept.end() ? nullptr : &it->second;
}
