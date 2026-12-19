// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/fell/judge.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace fell::judge {

namespace {
constexpr double CELL = 1.0 / 16; // m: a sixteenth's side
struct Point
{
	double x, z;
};
// Its cells' middle, in sixteenths.
Point middle(const Layer &layer);
// Its section modulus (m³) bending along `way` (a unit) about the line through `c` square to it.
double modulus(const Layer &layer, Point c, Point way);
} // namespace

Verdict judge(const Layer &left, const Layer &grown, const Load &load, double strength, double gravity)
{
	if (grown.empty())
		throw std::invalid_argument("fell::judge: a layer that grew no wood");
	const Point g = middle(grown);
	const Point l = left.empty() ? g : middle(left);
	// toward what's gone, and the way it leans over what's left
	Point way{ (g.x - l.x) + (load.x - l.x), (g.z - l.z) + (load.z - l.z) };
	const double length = std::hypot(way.x, way.z);
	way = length > 1e-6 ? Point{ way.x / length, way.z / length } : Point{ 1, 0 };
	if (left.empty())
		return { true, way.x, way.z, INFINITY };
	const double lean = std::max(0.0, ((load.x - l.x) * way.x + (load.z - l.z) * way.z) * CELL);
	const double asked = strength * modulus(grown, g, way) / SAFETY + load.mass * gravity * lean;
	const double used = asked / (strength * modulus(left, l, way));
	return { used >= 1, way.x, way.z, used };
}

namespace {

Point middle(const Layer &layer)
{
	double x = 0, z = 0;
	for (const v2s32 &c : layer) {
		x += c.X + 0.5;
		z += c.Y + 0.5;
	}
	return { x / layer.size(), z / layer.size() };
}

double modulus(const Layer &layer, Point c, Point way)
{
	double second = 0, furthest = 0;
	for (const v2s32 &p : layer) {
		const double d = ((p.X + 0.5 - c.x) * way.x + (p.Y + 0.5 - c.z) * way.z) * CELL;
		second += d * d * CELL * CELL + CELL * CELL * CELL * CELL / 12; // (each cell's own, about its middle)
		furthest = std::max(furthest, std::fabs(d));
	}
	return second / (furthest + CELL / 2);
}

} // namespace

} // namespace fell::judge
