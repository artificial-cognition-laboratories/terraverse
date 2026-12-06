// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/tiles/key.h"
#include "src/client/views/game/far/tiles/tiling.h"
#include <unordered_map>

namespace far {

/*
	Where each tile is: its middle on the planet (Tiling::middle) and half its
	diagonal, worked out once. Each costs a trip round the atlas
	(terragen::Atlas::at), and choosing asked for them several times a tile,
	each frame (sprint 114).
*/
class Places
{
public:
	struct Opts
	{
		const Tiling &tiling;
	};
	explicit Places(Opts o) : m_tiling(o.tiling) {}

	struct Place
	{
		Tiling::Vec middle;
		double half;
	};
	const Place &of(const Key &key) const;

private:
	const Tiling &m_tiling;
	mutable std::unordered_map<Key, Place, Key::Hash> m_places; // (hashed: asked twice a tile a frame)
};

} // namespace far
