// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/footfalls.h"
#include "library/universe/entities/figure/figure.h"
#include "src/client/app/output/sound/audio.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/platform/system/log.h"
#include <algorithm>
#include <cmath>
#include <optional>

namespace {
// nodes/s: a foot striking this fast is an ordinary walking step (force 1). A step's energy goes as the speed
// squared, so half as fast is a quarter: the store's soft takes; twice, four times: its hard ones. Measured on the
// recorded strides over flat ground (11 Dec): a foot lands at 1.45 nodes/s creeping (1.5 across), 2.7 walking
// (4.3), 3.9 running (7): its whole speed, along as well as down; down alone barely changes with pace.
constexpr float STRIKE = 2.7f;
constexpr float HOLD = 0.1f;   // s a foot's speed down is held: it's planted once it's still, just after it struck
constexpr float LIFTED = 0.08f; // s up before coming down again is a new step (a foot at the threshold, flickering)
constexpr float LAND = 4.0f;   // nodes/s down: a landing this hard is an ordinary blow
constexpr float JOLT = 2.5f;   // nodes/s down: softer than this, coming down is just a step

// What a foot meets: the water it's standing in if it is, or the ground under it (on cut ground the node just under
// the feet can be the air over a lower cell: then the one below). None: no matter, no sound.
std::optional<sound::Matter> met(Map &map, const NodeDefManager &nodes, v3f feet, v3s16 under);
} // namespace

Footfalls::Footfalls(Opts o) :
	m_audio(o.audio),
	m_nodes(o.nodes)
{}

void Footfalls::update(const figure::Posing &posing, Map &map, v3f feet, v3s16 under, v3f velocity, float dtime)
{
	if (dtime <= 0)
		return;
	const float held = std::exp(-dtime / HOLD);
	for (int side = 0; side < 2; side++) {
		// in the figure's frame: the body's going, and the foot's own swing on it (so which way it faces is nothing)
		const v3f sole = posing.foot(side);
		const float speed = m_known ? (posing.moving() + (sole - m_sole[side]) / dtime).getLength() : 0.0f;
		m_striking[side] = std::max(speed, m_striking[side] * held);
		m_sole[side] = sole;
		if (!posing.planted(side))
			m_lifted[side] += dtime;
	}
	m_known = true;

	if (posing.airborne()) {
		m_airborne = true;
		m_falling = std::max(-velocity.Y, 0.0f);
		m_planted[0] = m_planted[1] = false;
		return;
	}
	const std::optional<sound::Matter> matter = met(map, m_nodes, feet, under);
	if (m_airborne) {
		m_airborne = false;
		m_planted[0] = posing.planted(0);
		m_planted[1] = posing.planted(1);
		m_lifted[0] = m_lifted[1] = 0;
		if (matter && m_falling >= JOLT) {
			const float force = (m_falling / LAND) * (m_falling / LAND); // energy, as the speed squared
			m_audio.play({/* event */ "land", /* matter */ *matter, /* at */ feet, /* force */ force, /* own */ true});
			return;
		}
	}
	for (int side = 0; side < 2; side++) {
		const bool planted = posing.planted(side);
		if (planted && !m_planted[side] && m_lifted[side] >= LIFTED && matter) {
			const float strike = m_striking[side];
			const float force = std::clamp((strike / STRIKE) * (strike / STRIKE), 0.05f, 9.0f);
			verbosestream << "Footfalls: " << (side ? "left" : "right") << " struck at " << strike << " nodes/s, force "
					<< force << ", going " << v3f(velocity.X, 0, velocity.Z).getLength() << " nodes/s" << std::endl;
			m_audio.play({/* event */ "step", /* matter */ *matter, /* at */ feet, /* force */ force, /* own */ true});
			m_striking[side] = 0;
		}
		if (planted)
			m_lifted[side] = 0;
		m_planted[side] = planted;
	}
}

namespace {

std::optional<sound::Matter> met(Map &map, const NodeDefManager &nodes, v3f feet, v3s16 under)
{
	bool valid;
	const MapNode in = map.getNode(floatToInt(feet * BS + v3f(0, 0.1f * BS, 0), BS), &valid);
	if (valid) {
		const std::optional<sound::Matter> &wet = nodes.get(in).sound;
		if (wet && wet->hold == sound::Hold::LIQUID)
			return wet;
	}
	for (const v3s16 at : {under, under - v3s16(0, 1, 0)}) {
		const MapNode n = map.getNode(at, &valid);
		if (valid && nodes.get(n).sound)
			return nodes.get(n).sound;
	}
	return std::nullopt;
}

} // namespace
