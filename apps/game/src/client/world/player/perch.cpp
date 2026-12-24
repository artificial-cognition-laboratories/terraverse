// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/perch.h"
#include "src/client/world/objects/localplayer.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/content/sunk.h"
#include "src/engine/runtime/state/map/map.h"
#include <cmath>

namespace {
// The way a block faces, placed facing `facing` (4dir): its front toward whoever placed it, −z as placed facing 0.
v3f frontOf(u8 facing);
// The view turned to look along `front`.
void face(LocalPlayer &player, v3f front);
} // namespace

bool Perch::sit(const NodeDefManager &ndef, Map &map, v3s16 p, LocalPlayer &player)
{
	const MapNode n = map.getNode(p);
	const ContentFeatures &f = ndef.get(n);
	const int seat = itemgroup_get(f.groups, "seat"), bed = itemgroup_get(f.groups, "bed");
	if (!seat && !bed)
		return false;
	const v3f node = intToFloat(p, 1.f);
	// (its seat's height over its floor, lowered as far as it's sunk onto cut ground: sprint 202)
	const float height = (seat ? seat / 16.f : 0.5f) - sunk::depth(f, n.param2) / 16.f;
	m_at = At{ .seat = node + v3f(0, height - 0.5f, 0), .front = frontOf(n.param2 & 0x03), .node = node };
	face(player, m_at->front);
	return true;
}

void Perch::hold(LocalPlayer &player, const std::function<bool(v3s16)> &solid)
{
	if (!m_at)
		return;
	if (player.getPlayerControl().jump) {
		rise(player, solid);
		return;
	}
	player.setPosition((m_at->seat - v3f(0, SIT, 0)) * BS);
	player.setSpeed(v3f(0));
}

void Perch::rise(LocalPlayer &player, const std::function<bool(v3s16)> &solid)
{
	if (!m_at)
		return;
	// stood in front of it, its feet on the floor; on it if that's taken
	const v3f ahead = m_at->node + m_at->front - v3f(0, 0.5f, 0);
	const v3s16 at = floatToInt(ahead * BS + v3f(0, 0.1f * BS, 0), BS);
	const bool clear = !solid(at) && !solid(at + v3s16(0, 1, 0));
	player.setPosition((clear ? ahead : m_at->node + v3f(0, 0.5f, 0)) * BS);
	player.setSpeed(v3f(0));
	m_at.reset();
}

figure::Seat Perch::seat() const
{
	return m_at ? figure::Seat{ .ahead = m_at->front, .up = v3f(0, 1, 0) } : figure::Seat{};
}

namespace {

v3f frontOf(u8 facing)
{
	// as 4dir turns −z: a quarter (x, z) → (z, −x) each
	static const v3f FRONT[4] = { v3f(0, 0, -1), v3f(-1, 0, 0), v3f(0, 0, 1), v3f(1, 0, 0) };
	return FRONT[facing & 0x03];
}

void face(LocalPlayer &player, v3f front)
{
	const float yaw = std::atan2(-front.X, front.Z);
	player.turnWithGround(std::remainder(yaw - player.getYaw() * core::DEGTORAD, 2 * core::PI));
}

} // namespace
