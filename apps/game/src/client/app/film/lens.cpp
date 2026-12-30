// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/film/lens.h"
#include <algorithm>
#include <cmath>

namespace film::lens {

namespace {
constexpr float HALF_FRAME = 18; // mm, half a full frame's width: what a lens's mm are said against
float halton(u32 i, u32 base);
}

camera::Pose through(const camera::Pose &pose, const Glass &glass, u32 sub)
{
	const u32 i = sub + 1;
	const v3f right = pose.up.crossProduct(pose.look).normalize();
	const float half = std::tan(pose.wide * core::DEGTORAD / 2); // the picture's half width, a node away
	const float pixel = 2 * half / glass.across;
	v3f look = pose.look + right * ((halton(i, 2) - 0.5f) * pixel) + pose.up * ((halton(i, 3) - 0.5f) * pixel);
	camera::Pose out = pose;
	if (glass.aperture > 0) {
		const float open = HALF_FRAME / half / 1000 / (2 * glass.aperture); // nodes, half across
		const float focus = std::max(0.2f, glass.focus);
		const float off = std::sqrt(halton(i, 5)) * open, round = halton(i, 7) * 2 * core::PI;
		const v3f moved = right * (off * std::cos(round)) + pose.up * (off * std::sin(round));
		look = look * focus - moved;
		out.at += moved;
	}
	out.look = look.normalize();
	return out;
}

namespace {

float halton(u32 i, u32 base)
{
	float share = 1, out = 0;
	for (; i > 0; i /= base) {
		share /= base;
		out += share * (i % base);
	}
	return out;
}

} // namespace

} // namespace film::lens
