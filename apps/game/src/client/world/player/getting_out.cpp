// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/getting_out.h"
#include "src/engine/runtime/sim/machines/workshop/motion.h"
#include <algorithm>
#include <cmath>

namespace getting_out {

namespace {

constexpr float GAP = 0.45f;   // nodes from its side to their middle
constexpr float HALF = 0.3f;   // and theirs to their own
constexpr int UP = 2, DOWN = 3; // nodes from the seat's that the ground's looked for

// Room for someone whose feet are in that node, stood there.
bool room(const Opts &o, v3f at, int y)
{
	for (const float x : { -HALF, HALF })
		for (const float z : { -HALF, HALF })
			for (const int up : { 0, 1 })
				if (o.solid(v3s16(std::lround(at.X + x), y + up, std::lround(at.Z + z))))
					return false;
	return true;
}

// The lowest they'd stand there, from about the seat's height.
std::optional<v3f> standing(const Opts &o, v3f at)
{
	const int from = std::lround(at.Y);
	for (int y = from; y <= from + UP; y++) {
		if (!room(o, at, y))
			continue;
		while (y > from - DOWN && room(o, at, y - 1))
			y--;
		float up = 0; // cut or loose ground there, short of solid
		for (const float x : { -HALF, HALF })
			for (const float z : { -HALF, HALF })
				up = std::max(up, o.filled(v3s16(std::lround(at.X + x), y, std::lround(at.Z + z))));
		return v3f(at.X, y - 0.5f + up + 0.02f, at.Z);
	}
	return std::nullopt;
}

} // namespace

aabb3f extent(const physics::Assembly &a)
{
	aabb3f all = a.bodies.at(0).boxes.at(0).box;
	for (const physics::Box &b : a.bodies[0].boxes)
		all.addInternalBox(b.box);
	for (const physics::Wheel &w : a.wheels) {
		const v3f side = w.axis * w.half_width;
		const v3f round(w.radius * std::sqrt(std::max(0.f, 1 - w.axis.X * w.axis.X)), w.radius,
				w.radius * std::sqrt(std::max(0.f, 1 - w.axis.Z * w.axis.Z)));
		for (const float s : { -1.f, 1.f }) {
			all.addInternalPoint(w.centre + side * s + round);
			all.addInternalPoint(w.centre + side * s - round);
		}
	}
	return all;
}

float height(const shape::Shape &s)
{
	for (int y = 15; y >= 0; y--)
		for (int x = 0; x < 16; x++)
			for (int z = 0; z < 16; z++)
				if (s.has(v3s16(x, y, z)))
					return (y + 1) / 16.f;
	return 0;
}

std::optional<v3f> place(const Opts &o)
{
	const v3f right = v3f(0, 1, 0).crossProduct(o.facing);
	const v3f seat = v3f::from(o.machine.position) + workshop::turned(o.machine.rotation, o.seat);
	const v3f side = workshop::turned(o.machine.rotation, right).dotProduct(o.look) > 0 ? right : right * -1.f;
	for (const v3f &way : { side, side * -1.f, o.facing * -1.f, o.facing }) {
		// as far as it goes that way, from the seat
		v3f corners[8];
		o.extent.getEdges(corners);
		float far = -INFINITY;
		for (const v3f &c : corners)
			far = std::max(far, (c - o.seat).dotProduct(way));
		v3f out = workshop::turned(o.machine.rotation, way);
		out.Y = 0;
		if (out.getLengthSQ() < 0.1f)
			continue; // on its side, that way's up or down
		if (const std::optional<v3f> at = standing(o, seat + out.normalize() * (far + GAP)))
			return at;
	}
	return std::nullopt;
}

} // namespace getting_out
