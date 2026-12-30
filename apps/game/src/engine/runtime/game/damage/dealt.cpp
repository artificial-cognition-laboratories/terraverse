// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/damage/dealt.h"

#include "src/engine/engine.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/network/networkpacket.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"

namespace damage {

namespace {
constexpr u8 HEAD = 1, KILLED = 2, CRITICAL = 4;
// Where on `to` a blow with nowhere of its own landed: its chest, or its head for one there
v3f struck(ServerActiveObject &to, const PlayerHPChangeReason &why);
}

void tell(ServerActiveObject &to, s32 was, s32 now, const PlayerHPChangeReason &why)
{
	if (now >= was || !why.object || why.object == &to || why.object->getType() != ACTIVEOBJECT_TYPE_PLAYER)
		return;
	RemotePlayer *striker = static_cast<PlayerSAO *>(why.object)->getPlayer();
	if (!striker || !to.getEnv())
		return;
	const Dealt d{ .at = why.at.value_or(struck(to, why)), .amount = (u16)std::min<s32>(was - now, U16_MAX),
		.head = why.part == "head", .killed = now <= 0, .critical = why.critical };
	to.getEnv()->world().people.dealt(striker, d);
}

namespace wire {
void write(NetworkPacket &pkt, const Dealt &d)
{
	pkt << d.at << d.amount << (u8)((d.head ? HEAD : 0) | (d.killed ? KILLED : 0) | (d.critical ? CRITICAL : 0));
}

Dealt read(NetworkPacket &pkt)
{
	Dealt d;
	u8 flags;
	pkt >> d.at >> d.amount >> flags;
	d.head = flags & HEAD;
	d.killed = flags & KILLED;
	d.critical = flags & CRITICAL;
	return d;
}
} // namespace wire

namespace {
v3f struck(ServerActiveObject &to, const PlayerHPChangeReason &why)
{
	aabb3f box{ v3f(), v3f() };
	const v3f at = to.getBasePosition();
	if (!to.getCollisionBox(&box)) // (an absolute box: where it is now)
		return at / BS + v3f(0, 1, 0);
	const float up = why.part == "head" ? 0.9f : 0.65f;
	return v3f((box.MinEdge.X + box.MaxEdge.X) / 2, box.MinEdge.Y + (box.MaxEdge.Y - box.MinEdge.Y) * up, (box.MinEdge.Z + box.MaxEdge.Z) / 2) / BS;
}
} // namespace

} // namespace damage
