// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/blocks/holding.h"

#include "src/client/world/blocks/decoder.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/platform/network/networkpacket.h"
#include <algorithm>
#include <set>

namespace blocks {

namespace {
// What reads the map; the first NODE_CHANGES are a node's change, its position first.
constexpr ToClientCommand READS[] = { TOCLIENT_ADDNODE, TOCLIENT_REMOVENODE, TOCLIENT_FILL, TOCLIENT_SHAPE,
	TOCLIENT_PLOT, TOCLIENT_PLACED, TOCLIENT_NODEMETA_CHANGED, TOCLIENT_WINDOW, TOCLIENT_ATLAS };
constexpr size_t NODE_CHANGES = 6;
} // namespace

bool Holding::reads(ToClientCommand command)
{
	return std::find(std::begin(READS), std::end(READS), command) != std::end(READS);
}

bool Holding::hold(const NetworkPacket &pkt)
{
	const std::optional<v3s16> block = blockOf(pkt);
	// after one held for every block, everything waits
	const bool behind_all = std::any_of(m_held.begin(), m_held.end(), [](const Held &h) { return !h.block; });
	std::optional<u64> after;
	if (!block) {
		if (!m_held.empty() || o.decoder.pending())
			after = o.decoder.added();
	} else {
		after = o.decoder.pending(*block);
		// behind a change held to its block, or one held for all, it waits as well (for nothing more)
		if (!after && (behind_all || std::any_of(m_held.begin(), m_held.end(), [&](const Held &h) { return h.block == block; })))
			after = 0;
	}
	if (!after)
		return false;
	m_held.push_back({ *after, block, std::make_unique<NetworkPacket>(pkt) });
	return true;
}

std::vector<std::unique_ptr<NetworkPacket>> Holding::free(u64 through)
{
	std::vector<std::unique_ptr<NetworkPacket>> out;
	std::set<v3s16> waiting; // blocks with a change still held: what follows to them waits
	bool all_wait = false;   // one held for every block is still held: everything after waits
	for (auto it = m_held.begin(); it != m_held.end();) {
		const bool behind = all_wait || (it->block ? waiting.count(*it->block) > 0 : !waiting.empty());
		const bool in = it->block ? !o.decoder.open(it->after) : it->after <= through;
		if (!behind && in) {
			out.push_back(std::move(it->pkt));
			it = m_held.erase(it);
			continue;
		}
		if (it->block)
			waiting.insert(*it->block);
		else
			all_wait = true;
		++it;
	}
	return out;
}

std::optional<v3s16> Holding::blockOf(const NetworkPacket &pkt)
{
	const ToClientCommand command = (ToClientCommand)pkt.getCommand();
	if (std::find(std::begin(READS), std::begin(READS) + NODE_CHANGES, command) == std::begin(READS) + NODE_CHANGES)
		return std::nullopt;
	NetworkPacket read(pkt); // (its position read off a copy, from its start: the packet's handled as it came)
	read.seek(0);
	v3s16 p;
	read >> p;
	return getNodeBlockPos(p);
}

} // namespace blocks
