// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/world/run/machines/piece/crowns.h"

#include "src/shared/base/exceptions.h"
#include "src/shared/util/data/serialize.h"

namespace piece::crowns {

std::vector<Machine::Crown> read(std::istream &is)
{
	std::vector<Machine::Crown> out(readU16(is));
	for (Machine::Crown &c : out) {
		c.sprig.forest = readU32(is);
		c.sprig.id = readU32(is);
		c.sprig.pose = readU8(is);
		c.foot = readV3S16(is);
		if (!c.sprig.crown())
			throw SerializationError("machine: a crown whose sprig isn't a tree's");
	}
	return out;
}

void write(std::ostream &os, const std::vector<Machine::Crown> &crowns)
{
	writeU16(os, u16(crowns.size()));
	for (const Machine::Crown &c : crowns) {
		writeU32(os, c.sprig.forest);
		writeU32(os, c.sprig.id);
		writeU8(os, c.sprig.pose);
		writeV3S16(os, c.foot);
	}
}

} // namespace piece::crowns
