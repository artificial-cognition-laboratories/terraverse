// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/view/ground_bounce.h"
#include "src/engine/render/map/mesh/node_visuals.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/platform/util/math/numeric.h"
#include <algorithm>
#include <cmath>
#include <optional>

namespace {

// Tuning, by eye
constexpr float SAMPLE_EVERY = 0.25f; // s
constexpr int REACH = 8;              // nodes round the eye it's sampled in, each way
constexpr int SPACING = 2;            // nodes between the columns sampled
constexpr int ABOVE = 6, BELOW = 24;  // nodes over and under the eye each column's top's looked for in
constexpr float EASE = 1.5f;          // the share of the way to what's sampled it goes a second
constexpr float MOST = 0.6f;          // the brightest albedo it bounces (fresh snow's under the sun's still not a mirror)

std::optional<video::SColorf> topOf(Map &map, const NodeDefManager &ndef, v3s16 column, int from, int to);

} // namespace

GroundBounce::GroundBounce(Opts o) :
	o(o)
{}

video::SColorf GroundBounce::update(Map &map, v3f eye, float dtime)
{
	m_since += dtime;
	if (m_since >= SAMPLE_EVERY) {
		m_since = 0;
		const v3s16 at = floatToInt(eye, 1);
		video::SColorf sum(0, 0, 0);
		int found = 0;
		for (int dz = -REACH; dz <= REACH; dz += SPACING)
			for (int dx = -REACH; dx <= REACH; dx += SPACING)
				if (const auto c = topOf(map, o.ndef, v3s16(at.X + dx, 0, at.Z + dz), at.Y + ABOVE, at.Y - BELOW)) {
					sum.r += c->r, sum.g += c->g, sum.b += c->b;
					found++;
				}
		// (none found, as high in the air or over the unloaded: the last stands)
		if (found)
			m_target = video::SColorf(sum.r / found, sum.g / found, sum.b / found);
	}
	const float t = std::min(1.f, dtime * EASE);
	m_albedo.r += (m_target.r - m_albedo.r) * t;
	m_albedo.g += (m_target.g - m_albedo.g) * t;
	m_albedo.b += (m_target.b - m_albedo.b) * t;
	return m_albedo;
}

namespace {

// The colour of a column's top, the first thing to stand on or a liquid from `from` down to `to` (linear); none, if
// there's none loaded
std::optional<video::SColorf> topOf(Map &map, const NodeDefManager &ndef, v3s16 column, int from, int to)
{
	for (int y = from; y >= to; y--) {
		bool valid = false;
		const MapNode n = map.getNode(v3s16(column.X, y, column.Z), &valid);
		if (!valid)
			return std::nullopt;
		const ContentFeatures &f = ndef.get(n);
		if (!(f.walkable || f.isLiquid()) || !f.visuals)
			continue;
		// as a map would colour it: its tint, times its texture's average
		const video::SColor tint = f.visuals->getColor(f, n.param2), average = f.visuals->average_color;
		const auto linear = [](u32 a, u32 b) { return std::min(MOST, std::pow(a * b / (255.f * 255.f), 2.2f)); };
		return video::SColorf(linear(tint.getRed(), average.getRed()), linear(tint.getGreen(), average.getGreen()),
				linear(tint.getBlue(), average.getBlue()));
	}
	return std::nullopt;
}

} // namespace
