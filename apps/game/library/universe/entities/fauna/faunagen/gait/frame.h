// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <cmath>

namespace fauna {

// How far one end of the body (its hips, its shoulders) has turned this step, as it carries its legs: swung
// (yaw, radians: its front toward its right) and rolled (radians: its right side down).
struct Girdle
{
	float yaw = 0, roll = 0;
};

// `v` turned by `angle` (radians, right-handed) about the unit `axis`.
inline v3f turned(v3f v, v3f axis, float angle);

/*
	The body's frame this step: the rest body carried onto the line from its
	hips to its shoulders as they stand now (a bird's: level ahead of its
	hips), so a slope or a rock tilts all of it, and a point of the rig at
	rest has one place in the world. Each end turns with its girdle, and a
	point between them part way: so a leg's top, the neck's foot and the
	tail's root ride the spine as it swings.
*/
struct BodyFrame
{
	v3f hind, axis, up, right;         // the hips' middle, and the body's ahead, up and right, in the world
	v3f rest_hind, rest_axis, rest_up; // the same at rest, body frame
	float length = 1;                  // hips to shoulders, along the axis
	Girdle hinds, fronts;

	// A point of the rig at rest, where it is now.
	v3f place(v3f p) const
	{
		const v3f q(0, p.Y - rest_hind.Y, p.Z - rest_hind.Z);
		const float along = q.dotProduct(rest_axis);
		const v3f rigid = hind + axis * along + up * q.dotProduct(rest_up) + right * p.X;
		// turned about the spine's point beside it (an end's, past the end)
		const float t = along < 0 ? 0 : along > length ? 1 : along / length;
		const v3f centre = hind + axis * (t * length);
		const float yaw = hinds.yaw + (fronts.yaw - hinds.yaw) * t, roll = hinds.roll + (fronts.roll - hinds.roll) * t;
		return centre + turned(turned(rigid - centre, up, yaw), axis, -roll);
	}
	// The spine's way at an end, turned with its girdle.
	v3f way(const Girdle &g) const { return turned(axis, up, g.yaw); }
};

inline v3f turned(v3f v, v3f axis, float angle)
{
	if (angle == 0)
		return v;
	const float c = std::cos(angle), s = std::sin(angle);
	return v * c + axis.crossProduct(v) * s + axis * (axis.dotProduct(v) * (1 - c));
}

} // namespace fauna
