// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/platform/network/ahead.h"
#include "src/server/platform/network/natural_sends.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"

Ahead::Ahead(Opts o) : m_reach(o.reach) {}

Ahead::Picked Ahead::pick(const Ask &ask) const
{
	Picked out;
	const bool makes = ask.natural.makes(ask.peer);
	for (const Reach::Block &b : m_reach.along(ask.at, ask.velocity)) {
		if (out.send.size() >= ask.room)
			break;
		if (blockpos_over_max_limit(b.pos) || ask.sent(b.pos))
			continue;
		MapBlock *block = ask.map.getBlockNoCreateNoEx(b.pos);
		if (block && block->isGenerated())
			block->resetUsageTimer();
		else {
			// to a client that makes land, never made goes as soon as that's known (a look on
			// disk), not once the server's made it; the server still makes it, for what of its
			// own goes there (a vehicle), and sends it again then
			const bool unmade = makes && ask.natural.unmade(b.pos);
			if (makes && !unmade)
				ask.emerge.enqueueBlockEmergeEx(b.pos, ask.peer, 0, &NaturalSends::found, &ask.natural);
			else
				ask.emerge.enqueueBlockEmerge(ask.peer, b.pos, true); // (refused when the queue's full: asked again next step)
			if (!unmade)
				continue;
		}
		out.send.push_back(b);
		out.blocks.insert(b.pos);
	}
	return out;
}
