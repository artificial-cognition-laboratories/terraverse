// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/voxel/shape.h"
#include <algorithm>
#include <cmath>

namespace fauna::shape {

namespace {
constexpr float SQUARE = 3.2f; // a round's squareness: 2 an ellipse, more a box with its edges rounded

// Which way a part may be one cube thick (a slab), not two: an ear flat across, a folded wing and a tail's fan; a
// bird's bare foot bone a single column.
enum class Slab : uint8_t { None, Wide, Tall, Both };
// clang-format off
constexpr Slab SLABS[] = {
	Slab::None, // Torso
	Slab::None, // Neck
	Slab::None, // Skull
	Slab::None, // Snout
	Slab::Tall, // Ear
	Slab::None, // Upper
	Slab::None, // Lower
	Slab::None, // Meta
	Slab::None, // Paw
	Slab::None, // Tail
	Slab::Wide, // Wing
	Slab::Both, // Shank
	Slab::Tall, // Fan
	Slab::None, // Horn
};
// clang-format on
static_assert(sizeof(SLABS) == PARTS, "a slab for every part");
v3f unit(v3f v, v3f otherwise);
}

v3f Frame::local(v3f p) const
{
	return turnIn(p - from);
}

v3f Frame::world(v3f l) const
{
	return from + turnOut(l);
}

v3f Frame::turnIn(v3f n) const
{
	return v3f(n.dotProduct(side), n.dotProduct(tall), n.dotProduct(dir));
}

v3f Frame::turnOut(v3f n) const
{
	return side * n.X + tall * n.Y + dir * n.Z;
}

// (as body.cpp places a beam: its side as the pose says, square to it)
Frame frame(const Placed &p)
{
	const v3f up(0, 1, 0);
	const v3f d = p.to - p.from;
	const v3f dir = unit(d, v3f(0, 0, 1));
	const v3f side = unit(p.side - dir * p.side.dotProduct(dir), std::fabs(dir.Y) < 0.9f ? up.crossProduct(dir) : v3f(1, 0, 0));
	return Frame{ p.from, side, unit(dir.crossProduct(side), up), dir, d.getLength() };
}

Round round(const Bone &bone, float grain)
{
	// two cubes across (an ear, a wing a slab one cube thick): what reads as a leg, at the grain
	const Slab slab = SLABS[size_t(bone.part)];
	const bool thinWide = slab == Slab::Wide || slab == Slab::Both, thinTall = slab == Slab::Tall || slab == Slab::Both;
	const float wide = thinWide ? grain * 0.5f : grain, tall = thinTall ? grain * 0.5f : grain;
	const auto least = [&](Girth g) { return Girth{ std::max(g.half_wide, wide), std::max(g.half_tall, tall) }; };
	const Girth from = least(bone.from), to = least(bone.to);
	return Round{ from, to, std::max(grain, 0.6f * std::min(from.half_wide, from.half_tall)) };
}

float distance(const Frame &f, const Round &r, v3f p)
{
	const v3f l = f.local(p);
	const float t = f.length > 0 ? std::clamp(l.Z / f.length, 0.0f, 1.0f) : 0;
	const float rw = r.from.half_wide + (r.to.half_wide - r.from.half_wide) * t;
	const float rt = r.from.half_tall + (r.to.half_tall - r.from.half_tall) * t;
	const float rc = std::min(rw, rt); // its ends rounded by its lesser half-girth
	const float past = l.Z < 0 ? l.Z : l.Z > f.length ? l.Z - f.length : 0;
	// a squircle round (flat on top and sides, its edges rounded), as blocks want: a round body cut into cubes is
	// terraces down its flanks
	const float q = std::pow(std::pow(std::fabs(l.X / rw), SQUARE) + std::pow(std::fabs(l.Y / rt), SQUARE) + std::pow(std::fabs(past / rc), SQUARE), 1 / SQUARE);
	return (q - 1) * rc;
}

float blend(float a, float b, float k)
{
	const float h = std::max(k - std::fabs(a - b), 0.0f) / k;
	return std::min(a, b) - h * h * k * 0.25f;
}

namespace {
v3f unit(v3f v, v3f otherwise)
{
	const float l = v.getLength();
	return l > 1e-9f ? v / l : otherwise;
}
} // namespace

} // namespace fauna::shape
