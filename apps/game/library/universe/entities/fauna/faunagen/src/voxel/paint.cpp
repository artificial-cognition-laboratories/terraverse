// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/voxel/paint.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace fauna::paint {

namespace {
// The colour a region wears: one, or the back's over the belly's (Shade::Counter).
enum class Shade : uint8_t { One, Counter };
struct RegionRow
{
	Shade shade;
	uint32_t Coat::*colour;
};
// clang-format off
constexpr std::array<RegionRow, REGIONS> REGION_ROWS = {{
	{ Shade::Counter, &Coat::back }, // Back
	{ Shade::One,     &Coat::legs }, // Legs
	{ Shade::Counter, &Coat::face }, // Face
	{ Shade::One,     &Coat::face }, // Ears
	{ Shade::Counter, &Coat::back }, // Tail
	{ Shade::One,     &Coat::feet }, // Feet
	{ Shade::One,     &Coat::feet }, // Nose
	{ Shade::One,     &Coat::back }, // Wings
}};
// clang-format on

// A 4×4 ordered dither's thresholds, 0..1: where a seam between two colours falls, cube by cube.
constexpr float BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
constexpr float SEAM = 0.42f, SEAM_WIDE = 0.2f; // where the belly gives way to the back, up a round (0 under, 1 on top)
constexpr float FLECKS[3] = { 0.92f, 1.0f, 1.06f }; // a cube's shade, by its hash

uint32_t hash(int x, int y, int z);
} // namespace

uint32_t colour(const Rig &rig, const Coat &coat, const shape::Frame &bone, const shape::Round &round, const Cube &cube, float grain)
{
	const Bone &b = rig.bones[size_t(cube.bone)];
	const RegionRow &row = REGION_ROWS[size_t(b.region)];
	const v3f l = bone.local(cube.at);
	uint32_t c = coat.*row.colour;
	if (b.part == Part::Snout && l.Z > bone.length - grain && l.Y > -0.3f * round.to.half_tall) {
		c = coat.feet; // its nose: the top of the snout's end
	} else if (row.shade == Shade::Counter && b.part != Part::Upper) {
		// how far up its round the cube is, by the bone's own top (a neck's mane, a tail's top), 0 under .. 1 on
		// top; a leg's upper bone is its region's colour alone (its "top" would be its front)
		const float t = bone.length > 0 ? std::clamp(l.Z / bone.length, 0.0f, 1.0f) : 0;
		const float tall = round.from.half_tall + (round.to.half_tall - round.from.half_tall) * t;
		const float up = std::clamp(0.5f + 0.5f * l.Y / tall, 0.0f, 1.0f);
		const float seam = SEAM + SEAM_WIDE * (BAYER[cube.x & 3][cube.z & 3] / 16.0f - 0.5f);
		c = up > seam ? c : coat.belly;
	}
	return shaded(c, FLECKS[hash(cube.x, cube.y, cube.z) % 3]);
}

float fleck(int x, int y, int z)
{
	return FLECKS[hash(x, y, z) % 3];
}

uint32_t shaded(uint32_t rgb, float by)
{
	uint32_t out = 0;
	for (int shift = 0; shift <= 16; shift += 8)
		out |= uint32_t(std::clamp(std::lround(float((rgb >> shift) & 0xff) * by), 0L, 255L)) << shift;
	return out;
}

namespace {
uint32_t hash(int x, int y, int z)
{
	uint32_t h = uint32_t(x) * 73856093u ^ uint32_t(y) * 19349663u ^ uint32_t(z) * 83492791u;
	h ^= h >> 13;
	h *= 0x5bd1e995u;
	return h ^ (h >> 15);
}
} // namespace

} // namespace fauna::paint
