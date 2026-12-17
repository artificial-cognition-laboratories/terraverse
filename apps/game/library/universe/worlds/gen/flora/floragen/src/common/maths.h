// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/common/vec.h"
#include <algorithm>
#include <cstdint>

/*
	What every part of flora computes with (not for flora's callers): fixed
	point vectors, the rolls, and ramps. All value functions.
*/
namespace flora {

using namespace terragen;
using terragen::div; // (not stdlib's)

constexpr fix R(int64_t hundredths) { return ratio(hundredths, 100); }

// 0 below lo, 1 above hi, a straight ramp between
inline fix ramp(fix v, fix lo, fix hi)
{
	return clamp(div(v - lo, hi - lo), 0, ONE);
}

inline uint32_t mix(uint32_t a, uint32_t b)
{
	uint32_t h = a ^ (b * 0x27d4eb2du);
	h = (h ^ (h >> 15)) * 0x2c1b3c6du;
	h = (h ^ (h >> 12)) * 0x297a2d39u;
	return h ^ (h >> 15);
}

// a value in lo..hi, from a seed and which draw it is
inline fix draw(uint32_t seed, uint32_t which, fix lo, fix hi)
{
	return lo + mul(hi - lo, (fix)(mix(seed, which) >> 16));
}

struct Rng
{
	uint32_t s;
	uint32_t next()
	{
		s += 0x9e3779b9u;
		uint32_t h = s;
		h = (h ^ (h >> 16)) * 0x85ebca6bu;
		h = (h ^ (h >> 13)) * 0xc2b2ae35u;
		return h ^ (h >> 16);
	}
	fix unit() { return (fix)(next() >> 16); } // 0 .. just under 1
	fix in(fix lo, fix hi) { return lo + mul(hi - lo, unit()); }
};

inline uint32_t hash3(int32_t x, int32_t y, int32_t z, uint32_t seed)
{
	uint32_t h = seed ^ ((uint32_t)x * 0x27d4eb2du) ^ ((uint32_t)y * 0x165667b1u) ^ ((uint32_t)z * 0x9e3779b1u);
	h = (h ^ (h >> 15)) * 0x2c1b3c6du;
	h = (h ^ (h >> 12)) * 0x297a2d39u;
	return h ^ (h >> 15);
}

inline V operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline V operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline V scaled(V a, fix k) { return { mul(a.x, k), mul(a.y, k), mul(a.z, k) }; }
inline int64_t square(V v) { return (int64_t)v.x * v.x + (int64_t)v.y * v.y + (int64_t)v.z * v.z; } // Q32
inline fix length(V v) { return (fix)isqrt((uint64_t)square(v)); }
inline V cross(V a, V b) { return { mul(a.y, b.z) - mul(a.z, b.y), mul(a.z, b.x) - mul(a.x, b.z), mul(a.x, b.y) - mul(a.y, b.x) }; }
inline V unit(V v, V otherwise = { 0, ONE, 0 })
{
	const fix len = length(v);
	if (len < 64)
		return otherwise;
	return { div(v.x, len), div(v.y, len), div(v.z, len) };
}

} // namespace flora
