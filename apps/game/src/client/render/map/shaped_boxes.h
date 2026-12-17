// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <optional>
#include <unordered_map>
#include <vector>

/*
	The client's cut and smoothed nodes' boxes (Map::getShapedBoxes), kept
	while the map's as it was (Map::changes). Working out smoothed ground's
	boxes reads the columns round it; a body moving read each node near it
	several times a frame, a few hundred boxes each time: tens of ms.
*/
class ShapedBoxes
{
public:
	// Its boxes, if kept (`changes` the map's now: anything kept from before is forgotten); none if not.
	const std::optional<std::vector<aabb3f>> *find(v3s16 p, u32 changes);
	// Keeps what was worked out for p (none: its definition's boxes).
	void keep(v3s16 p, std::optional<std::vector<aabb3f>> boxes) { m_kept[p] = std::move(boxes); }

private:
	static constexpr size_t MOST = 4096; // nodes kept: past it, all forgotten (a body's few hundred a frame)
	u32 m_changes = 0;
	std::unordered_map<v3s16, std::optional<std::vector<aabb3f>>> m_kept;
};
