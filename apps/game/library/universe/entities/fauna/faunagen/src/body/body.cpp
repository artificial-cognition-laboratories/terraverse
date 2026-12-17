// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/body/body.h"
#include <algorithm>
#include <cmath>

namespace fauna {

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

uint32_t blend(uint32_t a, uint32_t b, float t);
v3f unit(v3f v, v3f otherwise);
} // namespace

std::vector<Quad> body(const Rig &rig, const Pose &pose, const Coat &coat)
{
	std::vector<Quad> out;
	out.reserve(rig.bones.size() * 6);
	const v3f up(0, 1, 0);
	for (size_t b = 0; b < rig.bones.size(); b++) {
		const Bone &bone = rig.bones[b];
		const Placed &p = pose[b];
		const v3f dir = unit(p.to - p.from, v3f(0, 0, 1));
		const v3f side = unit(p.side - dir * p.side.dotProduct(dir), std::fabs(dir.Y) < 0.9f ? up.crossProduct(dir) : v3f(1, 0, 0));
		const v3f tall = unit(dir.crossProduct(side), up);
		const RegionRow &row = REGION_ROWS[size_t(bone.region)];
		const auto paint = [&](v3f offset) {
			if (row.shade == Shade::One)
				return coat.*row.colour;
			// how far up the beam's round this corner is, 0 under .. 1 on top
			const float t = std::clamp(0.5f + 0.5f * unit(offset, up).dotProduct(up), 0.0f, 1.0f);
			return blend(coat.belly, coat.*row.colour, t * t);
		};
		// corners: each end's, round the beam in order (+side +tall, −side +tall, −side −tall, +side −tall)
		const float sx[4] = { 1, -1, -1, 1 }, sy[4] = { 1, 1, -1, -1 };
		std::array<v3f, 4> from, to, offFrom, offTo;
		for (int i = 0; i < 4; i++) {
			offFrom[i] = side * (sx[i] * bone.from.half_wide) + tall * (sy[i] * bone.from.half_tall);
			offTo[i] = side * (sx[i] * bone.to.half_wide) + tall * (sy[i] * bone.to.half_tall);
			from[i] = p.from + offFrom[i];
			to[i] = p.to + offTo[i];
		}
		const auto face = [&](std::array<v3f, 4> c, std::array<uint32_t, 4> colour) {
			v3f n = (c[1] - c[0]).crossProduct(c[2] - c[0]);
			const v3f outward = (c[0] + c[1] + c[2] + c[3]) / 4 - (p.from + p.to) / 2;
			// wound so the corners' cross product points out: the side shell::Quads draws a face from
			// (as the game's plants are wound)
			if (n.dotProduct(outward) < 0) {
				std::swap(c[1], c[3]);
				std::swap(colour[1], colour[3]);
				n = -n;
			}
			out.push_back(Quad{ c, unit(n, up), colour });
		};
		for (int i = 0; i < 4; i++) {
			const int j = (i + 1) % 4;
			face({ from[i], from[j], to[j], to[i] }, { paint(offFrom[i]), paint(offFrom[j]), paint(offTo[j]), paint(offTo[i]) });
		}
		face({ from[0], from[1], from[2], from[3] }, { paint(offFrom[0]), paint(offFrom[1]), paint(offFrom[2]), paint(offFrom[3]) });
		// a snout's end is its nose
		const uint32_t tip = bone.part == Part::Snout ? coat.feet : 0;
		face({ to[3], to[2], to[1], to[0] }, tip ? std::array<uint32_t, 4>{ tip, tip, tip, tip }
				: std::array<uint32_t, 4>{ paint(offTo[3]), paint(offTo[2]), paint(offTo[1]), paint(offTo[0]) });
	}
	return out;
}

namespace {
uint32_t blend(uint32_t a, uint32_t b, float t)
{
	uint32_t out = 0;
	for (int shift = 0; shift <= 16; shift += 8) {
		const float x = float((a >> shift) & 0xff), y = float((b >> shift) & 0xff);
		out |= uint32_t(std::lround(x + (y - x) * t)) << shift;
	}
	return out;
}

v3f unit(v3f v, v3f otherwise)
{
	const float l = v.getLength();
	return l > 1e-9f ? v / l : otherwise;
}
} // namespace

} // namespace fauna
