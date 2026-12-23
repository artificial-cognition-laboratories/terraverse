// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/voxel/cover.h"
#include <algorithm>
#include <cmath>

namespace fauna::cover {

namespace {
constexpr float SHAG_CUBES = 2.5f; // cubes fur stands out at its longest
constexpr int TUFT = 2;            // cubes across a tuft: neighbours share a length, so fur clumps
constexpr float BLOTCH = 7.0f;     // cubes across a blotch of snow
constexpr uint32_t SNOW = 0xeef2f6, ICE = 0xb8d6ea;

// 0..1 by a cell, the same everywhere for it.
float noise(int x, int y, int z);
// 0..1, smooth across cells of `scale` m: a blotch's.
float smooth(v3f p, float scale);
} // namespace

float reach(const Rig &rig, float grain)
{
	return rig.shag * SHAG_CUBES * grain;
}

bool tuft(const Rig &rig, Part part, float outside, int i, int j, int k, float grain)
{
	if (rig.shag <= 0)
		return false;
	switch (part) {
	case Part::Paw: case Part::Skull: case Part::Snout: case Part::Horn: case Part::Fan: case Part::Wing: case Part::Shank:
		return false;
	default:
		break;
	}
	const auto cell = [](int v) { return v >= 0 ? v / TUFT : (v - TUFT + 1) / TUFT; };
	// each tuft its own length, from none to the rig's longest
	return outside <= reach(rig, grain) * noise(cell(i), cell(j), cell(k));
}

std::optional<uint32_t> frost(const Rig &rig, int open, v3f at, float grain)
{
	if (rig.frost <= 0)
		return std::nullopt;
	// caked deeper the frostier: its top alone, then the cube under it too
	if (open > int(rig.frost * 2))
		return std::nullopt;
	// lying where it falls: on its tops, patchy, more of them the frostier (a light dusting is a few patches)
	if (smooth(at, BLOTCH * grain) > 0.25f + rig.frost * 0.6f)
		return std::nullopt;
	return noise(int(std::floor(at.X / grain)), int(std::floor(at.Y / grain)), int(std::floor(at.Z / grain))) < 0.3f ? ICE : SNOW;
}

namespace {
float noise(int x, int y, int z)
{
	uint32_t h = uint32_t(x) * 73856093u ^ uint32_t(y) * 19349663u ^ uint32_t(z) * 83492791u;
	h ^= h >> 13;
	h *= 0x5bd1e995u;
	h ^= h >> 15;
	return float(h & 0xffff) / 65535.0f;
}

float smooth(v3f p, float scale)
{
	const v3f q = p / scale;
	const int x = int(std::floor(q.X)), y = int(std::floor(q.Y)), z = int(std::floor(q.Z));
	const float fx = q.X - x, fy = q.Y - y, fz = q.Z - z;
	const auto s = [](float t) { return t * t * (3 - 2 * t); };
	const auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
	const float u = s(fx), v = s(fy), w = s(fz);
	const auto n = [&](int dx, int dy, int dz) { return noise(x + dx, y + dy, z + dz); };
	return lerp(lerp(lerp(n(0, 0, 0), n(1, 0, 0), u), lerp(n(0, 1, 0), n(1, 1, 0), u), v),
			lerp(lerp(n(0, 0, 1), n(1, 0, 1), u), lerp(n(0, 1, 1), n(1, 1, 1), u), v), w);
}
} // namespace

} // namespace fauna::cover
