// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes.h"

class NetworkPacket;
class ServerActiveObject;
struct PlayerHPChangeReason;

/*
	Damage dealt (sprint 191): whoever struck a blow is told what it took, where it landed, and whether it
	was a headshot or a kill, for their client to show as a number popping off what they hit. For every hit by a
	player on anything with health, whatever dealt it (a shot, a punch, a spell, a mod's harm with them named):
	the engine's, never a mod's.
*/
namespace damage {

struct Dealt
{
	v3f at;              // nodes: where it landed
	u16 amount = 0;      // health taken
	bool head = false;   // struck in the head
	bool killed = false; // its last
	bool critical = false; // a critical blow (sprint 208)
};

// `to` went from `was` to `now` health for `why`: its striker told, if a player struck it.
void tell(ServerActiveObject &to, s32 was, s32 now, const PlayerHPChangeReason &why);

// TOCLIENT_DAMAGE: v3f at (nodes), u16 amount, u8 flags (1 head, 2 killed, 4 critical).
namespace wire {
void write(NetworkPacket &pkt, const Dealt &d);
Dealt read(NetworkPacket &pkt);
}

} // namespace damage
