// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/engine/platform/network/networkpacket.h"
#include "src/engine/platform/network/networkprotocol.h"
#include <deque>
#include <memory>
#include <optional>
#include <vector>

namespace blocks {

class Decoder;

/*
	Packets that read the map, held till what they read is in (sprint 145; narrowed in sprint 152). A
	node's change (added, removed, cut, filled) waits only for its own block, if that's still being
	decoded or made: held behind every block sent before it, a dig's answer waited on the whole land the
	client was making, up to 20 s. What reads more of the map (a block's metadata, the atlas's window)
	waits for every block sent before it, as before. Order is kept where it matters: a change waits for
	the changes held before it to the same block, and everything after one held for all waits for it.
*/
class Holding
{
public:
	struct Opts
	{
		Decoder &decoder;
	};
	explicit Holding(Opts o) : o(o) {}

	// Whether a packet of this kind reads the map.
	static bool reads(ToClientCommand command);
	// A packet that reads the map: held (true), or free to be handled now.
	bool hold(const NetworkPacket &pkt);
	// Those held that are free now the decoder's through this many, in the order they came.
	std::vector<std::unique_ptr<NetworkPacket>> free(u64 through);

private:
	struct Held
	{
		u64 after;                  // its block's ticket, or (waiting for all) how many the decoder must be through
		std::optional<v3s16> block; // whose block it waits for; none: every one before it
		std::unique_ptr<NetworkPacket> pkt;
	};
	// The block a node's change is in; none for a packet that reads more of the map.
	static std::optional<v3s16> blockOf(const NetworkPacket &pkt);
	Opts o;
	std::deque<Held> m_held;
};

} // namespace blocks
