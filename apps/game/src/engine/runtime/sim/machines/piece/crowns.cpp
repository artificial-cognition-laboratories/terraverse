// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/sim/machines/piece/crowns.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/util/data/serialize.h"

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

std::vector<Machine::Rod> readRods(std::istream &is)
{
	std::vector<Machine::Rod> out(readU16(is));
	for (Machine::Rod &r : out) {
		r.a = readV3F32(is);
		r.b = readV3F32(is);
		r.radius = readF32(is);
		r.density = readF32(is);
		if (!(r.radius > 0) || !std::isfinite(r.radius) || !(r.density >= 0) || !std::isfinite(r.density))
			throw SerializationError("machine: a rod of no radius, or a density less than none");
	}
	return out;
}

void writeRods(std::ostream &os, const std::vector<Machine::Rod> &rods)
{
	writeU16(os, u16(rods.size()));
	for (const Machine::Rod &r : rods) {
		writeV3F32(os, r.a);
		writeV3F32(os, r.b);
		writeF32(os, r.radius);
		writeF32(os, r.density);
	}
}

} // namespace piece::crowns
