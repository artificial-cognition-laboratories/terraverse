// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/flight/flight.h"
#include "src/engine/render/map/clientmap.h"
#include "src/client/world/objects/localplayer.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/util/math/numeric.h"
#include <cmath>

namespace {

const int LOOK = 32;             // nodes up and down a column the ground's looked for
const float FOLLOW = 1.5f;       // s the height takes to follow the ground (a trunk's a blip, not a hop)
const float PITCH = 8;           // degrees down it looks
const float AHEAD[] = { 0, 4, 8, 12 }; // nodes along the way the ground's looked at

} // namespace

std::optional<Flight::Pose> Flight::step(LocalPlayer &player, ClientMap &map, float dtime)
{
	if (m_done)
		return std::nullopt;
	m_time += dtime;
	if (m_time < o.settle)
		return std::nullopt; // (where the server stands the player is where it starts)
	if (!m_origin)
		m_origin = player.getPosition() / BS;
	const float flown = m_time - o.settle;
	if (flown >= o.seconds) {
		m_done = true;
		const std::string path = o.report();
		infostream << "Flight: done, the report's at " << path << std::endl;
		actionstream << "perf flight report: " << path << std::endl;
		return std::nullopt;
	}
	if (m_shot < o.shots && flown >= o.seconds * m_shot / o.shots) {
		m_shot++;
		o.shot();
	}
	// round the circle from its east, anticlockwise; it looks along its way
	const float a = flown * o.speed / o.radius;
	const v3f at = *m_origin + v3f(o.radius * std::cos(a) - o.radius, 0, o.radius * std::sin(a));
	// the highest ground here and a little ahead: it climbs at once, and comes down slowly (a trunk's a blip)
	std::optional<float> ground;
	for (float ahead : AHEAD) {
		const float b = a + ahead / o.radius;
		const v3f there = *m_origin + v3f(o.radius * std::cos(b) - o.radius, 0, o.radius * std::sin(b));
		if (const std::optional<float> g = groundAt(map, there))
			ground = ground ? std::max(*ground, *g) : *g;
	}
	if (ground)
		m_height = !m_height || *ground > *m_height ? *ground : *m_height + (*ground - *m_height) * std::min(1.f, dtime / FOLLOW);
	const float y = (m_height ? *m_height : m_origin->Y) + o.over;
	player.setSpeed(v3f(0, 0, 0));
	return Pose{ v3f(at.X, y, at.Z) * BS, a * core::RADTODEG, PITCH };
}

// The top of the first solid node down the column from over `at` (nodes); none if none's loaded.
std::optional<float> Flight::groundAt(ClientMap &map, v3f at) const
{
	const v3s16 p = floatToInt(at * BS, BS);
	const s16 top = (s16)((m_height ? *m_height : at.Y) + LOOK);
	for (s16 y = top; y > top - 2 * LOOK; y--) {
		bool valid = false;
		const MapNode n = map.getNode(v3s16(p.X, y, p.Z), &valid);
		if (!valid)
			continue; // (not loaded yet: the air over it often isn't)
		if (o.ndef->get(n).walkable)
			return (float)y + 0.5f;
	}
	return std::nullopt;
}
