// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/form/shape/shape.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include <vector>

class NetworkPacket;

/*
	A hit (sprint 155, .agents/planning/sprint-155-breaking.md): what a strike took out of the world, and how
	it struck. An axe's bite is one; a bullet's and a blast's will be. The server takes the cells out of the
	map and tells the players near (TOCLIENT_HIT); their clients throw what was taken as chips. Told, never
	inferred from shapes changing: a cut or a dig changes them too, and mustn't spray.
*/
namespace breaking {

// What one node lost: its block (and its param2: a tree's wood is its species' colour of a palette), and its
// sixteenths that went.
struct Taken
{
	v3s16 node;
	content_t content;
	u8 param2;
	shape::Shape cells;
};

struct Hit
{
	v3f from;    // nodes: where it struck
	v3f dir;     // the way it was going, a unit vector
	float speed; // m/s what it took leaves at, at most: the nearest to where it struck
	std::vector<Taken> taken;
};

// TOCLIENT_HIT's body.
namespace wire {
void write(NetworkPacket &pkt, const Hit &hit);
// Throws SerializationError (the packet's own) on one too short, and PacketError on one that isn't a hit.
Hit read(NetworkPacket &pkt);
} // namespace wire

} // namespace breaking
