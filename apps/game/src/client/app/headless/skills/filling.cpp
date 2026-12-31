// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/filling.h"
#include "src/client/app/headless/hands/things.h"
#include "src/client/app/headless/skills/placing.h"
#include "src/client/world/objects/localplayer.h"
#include "src/engine/build/define/content/nodedef.h"
#include <cmath>
#include <numbers>

namespace headless::skills {

using namespace navigate;
using Fill = works::Work::Fill;

namespace {

constexpr float GIVES_UP = 8;  // s
constexpr float SETTLES = 0.3f; // s: come down on it, and it's stayed
constexpr float CLEAR = 0.12f; // nodes its feet are over a block's top before it can be put under them (LocalPlayer's standing node)

} // namespace

Filling::Filling(const With &with, std::string item, const works::Work &work) : m_with(with), m_item(std::move(item)), m_work(work)
{
	if (m_work.fill == Fill::Ahead)
		m_ahead = placing(m_with, m_item, m_work.filled);
}

std::optional<Stepped> Filling::step(const Now &now)
{
	m_took += now.dt;
	if (m_ahead) {
		Stepped went = m_ahead->step(now);
		return went.end && !went.end->failed ? std::nullopt : std::optional<Stepped>(std::move(went));
	}
	if (featuresAt(m_with, m_work.filled).walkable) {
		m_since += now.dt;
		if (m_since > SETTLES && now.state.ground)
			return std::nullopt;
		return Stepped{ .keys = Keys{ .crouch = true, .yaw = now.yaw, .pitch = now.pitch }, .hands = Hands::Pressed{} };
	}
	m_since = 0;
	if (m_took > GIVES_UP)
		return failed({ "cant_build", "it couldn't put a block where the way needs one" });
	if (!m_held || now.resumed) {
		const int slot = m_with.things.slotOf(m_item);
		if (slot < 0)
			return failed({ "has_none", "it has no " + m_item + " left" });
		if (const std::optional<std::string> why = m_with.things.wield(slot))
			return failed({ "cant_hold", *why });
		m_held = true;
	}
	return m_work.fill == Fill::Under ? risen(now) : edged(now);
}

Stepped Filling::edged(const Now &now)
{
	// back to the way it's going, so the side of what it stands on is before it once it leans out
	const v3s16 out = m_work.to - nodeOf(m_work.stand + v3f(0, 0.1f, 0));
	const v3s16 from = m_work.filled - v3s16(out.X, 0, out.Z);
	const v3f side = v3f::from(from) + v3f(out.X, 0, out.Z) * 0.5f + v3f(0, 0.15f, 0);
	Keys keys = lookingAt(now, side);
	keys.yaw = std::atan2((float)out.X, -(float)out.Z);
	const PointedThing at = m_with.hands.toward(side);
	const bool sees = at.type == POINTEDTHING_NODE && at.node_undersurface == from && at.node_abovesurface == m_work.filled;
	const bool turned = std::abs(std::remainder(keys.yaw - now.yaw, 2 * std::numbers::pi_v<float>)) < 0.1f;
	keys.crouch = true;
	keys.back = turned && !sees;
	if (sees)
		keys.yaw = lookingAt(now, side).yaw;
	const PointedThing &looks = m_with.hands.at();
	const bool on = looks.type == POINTEDTHING_NODE && looks.node_undersurface == from && looks.node_abovesurface == m_work.filled;
	return { .keys = keys, .hands = Hands::Pressed{ .place = on } };
}

Stepped Filling::risen(const Now &now)
{
	const v3s16 under = m_work.filled - v3s16(0, 1, 0);
	const PointedThing &looks = m_with.hands.at();
	const bool down = looks.type == POINTEDTHING_NODE && looks.node_undersurface == under && looks.node_abovesurface == m_work.filled;
	const bool over = now.state.foot.Y > m_work.filled.Y + 0.5f + CLEAR;
	Keys keys{ .yaw = now.yaw, .pitch = lookingAt(now, v3f::from(under) + v3f(0, 0.5f, 0)).pitch };
	keys.jump = down && !over; // (held: let go early, it's only a hop)
	return { .keys = keys, .hands = Hands::Pressed{ .place = down && over } };
}

} // namespace headless::skills
