// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/surroundings.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/platform/util/math/numeric.h"
#include <cmath>

namespace {
constexpr int RAYS = 48;
constexpr int BOUNCES = 3;      // a path traced this far that's still bouncing is in an enclosed place
constexpr float REACH = 24.0f;  // nodes a leg goes: past this, what's there throws back too little, too late, to tell
constexpr float STEP = 0.5f;    // nodes along a ray between looks (a node is never stepped over)
constexpr float EVERY = 0.25f;  // s between castings: the surroundings change as fast as a person walks

// `n` ways spread evenly over the sphere (a Fibonacci lattice).
std::vector<v3f> spread(int n);
// A way off a surface with this normal, any way at all but into it, from a seed (leaves scatter sound).
v3f scattered(v3f normal, unsigned seed);
} // namespace

Surroundings::Surroundings(Opts o) :
	m_nodes(o.nodes),
	m_ways(spread(RAYS)),
	m_since(EVERY)
{}

std::optional<Surroundings::Heard> Surroundings::listen(Map &map, v3f ear, float dtime)
{
	m_since += dtime;
	if (m_since < EVERY)
		return std::nullopt;
	m_since = 0;
	m_casts++;
	std::vector<sound::space::Path> paths;
	paths.reserve(m_ways.size());
	for (unsigned i = 0; i < m_ways.size(); i++)
		paths.push_back(cast(map, ear, m_ways[i], i));
	return Heard{sound::space::echo(paths), sound::space::around(paths)};
}

sound::space::Path Surroundings::cast(Map &map, v3f from, v3f way, unsigned ray) const
{
	sound::space::Path path{{}, false};
	for (int b = 0; b < BOUNCES; b++) {
		const std::optional<Hit> hit = march(map, from, way, (m_casts * RAYS + ray) * BOUNCES + b);
		if (!hit) {
			path.escaped = true;
			return path;
		}
		path.bounces.push_back(hit->bounce);
		from = hit->at;
		way = hit->way;
	}
	return path;
}

std::optional<Surroundings::Hit> Surroundings::march(Map &map, v3f from, v3f way, unsigned scatter) const
{
	v3s16 was = floatToInt(from * BS, BS);
	for (float d = STEP; d <= REACH; d += STEP) {
		const v3f at = from + way * d;
		const v3s16 cell = floatToInt(at * BS, BS);
		if (cell == was)
			continue;
		bool valid;
		const MapNode n = map.getNode(cell, &valid);
		if (!valid)
			return std::nullopt; // not loaded: taken as open (it's far, or the world's edge)
		const ContentFeatures &f = m_nodes.get(n);
		// what throws sound back: the solid, water's face, and leaves (a canopy scatters and soaks, stood in or not)
		const bool leaves = f.sound && f.sound->hold == sound::Hold::FOLIAGE;
		const bool meets = f.walkable || leaves || (f.sound && f.sound->hold == sound::Hold::LIQUID);
		if (!meets) {
			was = cell;
			continue;
		}
		// the face it came in by: the axis it crossed (of several at a corner, the one it was going most along)
		const v3s16 crossed = cell - was;
		int axis = -1;
		for (int i = 0; i < 3; i++)
			if (crossed[i] != 0 && (axis < 0 || std::abs(way[i]) > std::abs(way[axis])))
				axis = i;
		v3f normal(0, 0, 0);
		normal[axis] = way[axis] > 0 ? -1.0f : 1.0f;
		v3f on = way;
		on[axis] = -on[axis];
		if (leaves)
			on = scattered(normal, scatter);
		return Hit{{d, std::abs(way[axis]), f.sound}, from + way * (d - STEP), on};
	}
	return std::nullopt;
}

namespace {

std::vector<v3f> spread(int n)
{
	const float golden = 3.14159265f * (3.0f - std::sqrt(5.0f));
	std::vector<v3f> ways;
	for (int i = 0; i < n; i++) {
		const float y = 1.0f - 2.0f * (i + 0.5f) / n;
		const float r = std::sqrt(1.0f - y * y);
		ways.emplace_back(r * std::cos(golden * i), y, r * std::sin(golden * i));
	}
	return ways;
}

v3f scattered(v3f normal, unsigned seed)
{
	// a cheap, even-enough hash to two numbers in [0, 1), then a way over the sphere, turned to the open side
	auto next = [&seed]() {
		seed = seed * 1664525u + 1013904223u;
		return float((seed >> 8) & 0xffffff) / float(0x1000000);
	};
	next();
	const float y = 1.0f - 2.0f * next(), r = std::sqrt(std::max(0.0f, 1.0f - y * y)), t = 6.2831853f * next();
	const v3f way(r * std::cos(t), y, r * std::sin(t));
	return way.dotProduct(normal) < 0 ? -way : way;
}

} // namespace
