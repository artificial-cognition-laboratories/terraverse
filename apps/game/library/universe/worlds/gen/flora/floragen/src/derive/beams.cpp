// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/derive/beams.h"
#include "library/universe/worlds/gen/flora/floragen/src/common/maths.h"

namespace flora {

namespace {

const fix STRAIGHT = ratio(985, 1000); // a beam runs on while the axis keeps this close to its way (cos)
const int32_t LONGEST = 8;             // points to a beam at most: a long one tapers in steps

Beam beam(V from, V to, fix half, Part part, int32_t axis, int32_t first, int32_t last);

} // namespace

std::vector<Beam> beams(const Graph &graph)
{
	const Part part = graph.woody ? Part::Wood : Part::Flesh;
	const fix thinnest = graph.grain * ONE / 32; // a beam's half-width at least: half a sixteenth
	std::vector<Beam> out;
	for (int32_t a = 0; a < (int32_t)graph.axes.size(); a++) {
		const Graph::Axis &axis = graph.axes[a];
		std::vector<Graph::Point> points{ { axis.from, axis.points.empty() ? 0 : axis.points[0].radius } };
		points.insert(points.end(), axis.points.begin(), axis.points.end());
		for (size_t i = 0; i + 1 < points.size();) {
			const V way = unit(points[i + 1].at - points[i].at);
			size_t j = i + 1;
			while (j + 1 < points.size() && (int32_t)(j - i) < LONGEST) {
				const V next = unit(points[j + 1].at - points[i].at);
				if (mul(next.x, way.x) + mul(next.y, way.y) + mul(next.z, way.z) <= STRAIGHT)
					break;
				if (graph.narrows && points[j + 1].radius < mul(points[i].radius, graph.narrows))
					break;
				j++;
			}
			out.push_back(beam(points[i].at, points[j].at, maxx(points[i].radius, thinnest), part, a, (int32_t)i, (int32_t)j));
			i = j;
		}
	}
	return out;
}

bool solid(const Beam &beam, int32_t grain)
{
	return beam.half >= grain * ONE / 16;
}

namespace {

Beam beam(V from, V to, fix half, Part part, int32_t axis, int32_t first, int32_t last)
{
	const V d = unit(to - from);
	const V other = fabsx(d.y) < R(90) ? V{ 0, ONE, 0 } : V{ ONE, 0, 0 };
	const V side = unit(cross(other, d), { ONE, 0, 0 });
	const V up = cross(d, side);
	return { from - scaled(d, half), to + scaled(d, half), d, side, up, half, part, axis, first, last };
}

} // namespace

} // namespace flora
