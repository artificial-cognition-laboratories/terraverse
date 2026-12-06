// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/land/terrain.h"
#include <functional>
#include <tuple>

namespace far {

// A tile as the held tiles and choosing file it: ordered (by level first) and hashed.
struct Key
{
	s32 level = 0, x = 0, z = 0, face = 0;
	Key() = default;
	Key(const TileKey &k) : level(k.level), x(k.x), z(k.z), face(k.face) {}
	Key(s32 level, s32 x, s32 z, s32 face) : level(level), x(x), z(z), face(face) {}
	bool operator<(const Key &o) const { return std::tie(level, face, x, z) < std::tie(o.level, o.face, o.x, o.z); }
	bool operator==(const Key &o) const { return level == o.level && face == o.face && x == o.x && z == o.z; }
	struct Hash
	{
		size_t operator()(const Key &k) const
		{
			return std::hash<u64>()(((u64)(u32)k.x * 0x9E3779B97F4A7C15ull) ^ ((u64)(u32)k.z << 21) ^ ((u64)k.level << 52) ^ ((u64)k.face << 58));
		}
	};
	TileKey tile() const { return { level, x, z, face }; }
	Key child(s32 c) const { return { level - 1, x * 2 + (c & 1), z * 2 + (c >> 1), face }; }
};

} // namespace far
