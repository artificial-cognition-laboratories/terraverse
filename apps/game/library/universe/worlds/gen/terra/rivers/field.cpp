// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/rivers/field.h"
#include "library/universe/worlds/gen/terra/rivers/rivers.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/grid.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/sphere.h"
#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include <algorithm>
#include <cmath>

namespace rivers {

namespace {
// Its surface's rise for a flow `ratio` of what its channel was cut for, in a channel `depth` deep
double riseFor(double ratio, double depth);
} // namespace

Rise riseOf(const Network &net, int32_t cell, double width)
{
	Rise r;
	if (width > 0 && net.mean(cell) > 0)
		r.run = (float)riseFor(net.discharge(cell) / net.mean(cell), channelDepth(width));
	if (net.shedding_mean(cell) > 0)
		r.stream = (float)riseFor(net.shedding(cell) / net.shedding_mean(cell), 1);
	return r;
}

std::optional<Base> baseOf(const terragen::World &world, const terragen::Ground &g, const terragen::Place &at)
{
	if (g.surface == terragen::Ground::NONE)
		return std::nullopt;
	Base b;
	b.surface = (double)g.surface / terragen::ONE;
	b.brim = (double)g.brim / terragen::ONE;
	b.stream = g.stream;
	if (g.stream) {
		// (a stream's catchment is its cells': as the network sheds them)
		const terragen::Sphere::Spot spot = terragen::gridSphere().spot(at.dir());
		for (int k = 0; k < 3; k++) {
			b.cells[k] = spot.cells[k];
			b.weights[k] = (float)spot.weights[k] / terragen::ONE;
		}
	} else if (g.river_cell >= 0) {
		// down its run: its cell's rise to its receiver's, where the next run starts
		const float t = std::clamp((float)g.river_t / terragen::ONE, 0.0f, 1.0f);
		b.cells[0] = g.river_cell;
		b.weights[0] = 1 - t;
		const int32_t r = world.grid().receiver[g.river_cell];
		if (r >= 0) {
			b.cells[1] = r;
			b.weights[1] = t;
		}
	}
	return b;
}

double surfaceOf(const Base &b, const RiseOf &rise)
{
	double sum = 0;
	for (int k = 0; k < 3; k++) {
		if (b.cells[k] < 0 || b.weights[k] <= 0)
			continue;
		const std::optional<Rise> r = rise(b.cells[k]);
		if (r)
			sum += b.weights[k] * (b.stream ? r->stream : r->run);
	}
	return b.surface + std::min(sum, b.brim);
}

Field::Field(Opts o) : m_opts(std::move(o)) {}

std::optional<Base> Field::base(int32_t x, int32_t z) const
{
	const int64_t key = ((int64_t)x << 32) | (uint32_t)z;
	{
		std::lock_guard<std::mutex> hold(m_lock);
		auto it = m_bases.find(key);
		if (it != m_bases.end())
			return it->second;
	}
	// (worked out unlocked: a ground's dear, and two threads making one agree)
	std::optional<Base> made = m_opts.column(x, z);
	std::lock_guard<std::mutex> hold(m_lock);
	if (m_bases.size() >= m_opts.most)
		m_bases.clear();
	m_bases.emplace(key, made);
	return made;
}

std::optional<std::optional<Base>> Field::kept(int32_t x, int32_t z) const
{
	std::lock_guard<std::mutex> hold(m_lock);
	auto it = m_bases.find(((int64_t)x << 32) | (uint32_t)z);
	if (it == m_bases.end())
		return std::nullopt;
	return it->second;
}

std::optional<float> Field::at(int32_t x, int32_t z, const RiseOf &rise) const
{
	const std::optional<Base> b = base(x, z);
	if (!b)
		return std::nullopt;
	return (float)(surfaceOf(*b, rise) * 16);
}

namespace {

double riseFor(double ratio, double depth)
{
	// depth goes as the flow's 0.4th power (a channel's hydraulic geometry), never under its bed
	// (over its generated surface it's held to its banks by its column's brim: surfaceOf)
	return std::max(depth * (std::pow(std::clamp(ratio, 0.0, 20.0), 0.4) - 1), -depth);
}

} // namespace

} // namespace rivers
