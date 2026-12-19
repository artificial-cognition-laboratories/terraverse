// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <cstdint>
#include <string>
#include <variant>

class NetworkPacket;

/*
	Effects told (sprint 183, TOCLIENT_EFFECT): the server says what's played, and each client plays it itself from
	its definition and seed (library/render/effects), so a burst of thousands of voxels is a few bytes. A definition
	goes to each player once, before the first play of it; a play's id is the server's, for moving or stopping it.
	Positions in nodes.
*/
namespace effects_wire {

// An effect's definition, as JSON (library/render/effects/src/read.h reads it)
struct Define
{
	std::string name, json;
};
// One played from `at`, pointing `dir`, flying at `velocity` (m/s: the client carries it on between moves). Held by
// an object (`object`, not 0), it goes where that does instead, `at` its offset in the object's own axes (x right, y
// up, z ahead). A line's or bolt's `length` (m; 0: its own) reaches what it struck.
struct Play
{
	std::string name;
	uint32_t id = 0;
	v3f at, dir, velocity;
	uint64_t seed = 0;
	uint16_t object = 0;
	float length = 0;
};
// Where it's got to (the server's word: the client's carrying it on is corrected)
struct Move
{
	uint32_t id = 0;
	v3f at, dir, velocity;
};
// It throws no more; what it threw lives on
struct Stop
{
	uint32_t id = 0;
};
using Message = std::variant<Define, Play, Move, Stop>;

void write(NetworkPacket &pkt, const Message &m);
// Throws SerializationError (the packet's own) on one too short, and PacketError on one that isn't an effect's.
Message read(NetworkPacket &pkt);

} // namespace effects_wire
