// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/breaking/hit.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/network/networkpacket.h"
#include <cmath>
#include <sstream>

namespace breaking::wire {

namespace {
constexpr size_t MOST_TAKEN = 4096; // nodes one hit tells of: past this it isn't one
} // namespace

void write(NetworkPacket &pkt, const Hit &hit)
{
	pkt << hit.from << hit.dir << hit.speed << u16(hit.taken.size());
	for (const Taken &t : hit.taken) {
		pkt << t.node << t.content << t.param2;
		std::ostringstream os(std::ios::binary);
		t.cells.serializeFine(os); // (every sixteenth, 512 bytes: what a strike takes is cut finer than quarters)
		pkt.putRawString(os.str());
	}
}

Hit read(NetworkPacket &pkt)
{
	Hit hit;
	u16 count;
	pkt >> hit.from >> hit.dir >> hit.speed >> count;
	if (count > MOST_TAKEN || !std::isfinite(hit.speed) || hit.speed < 0 || !std::isfinite(hit.dir.getLengthSQ()))
		throw PacketError("a hit that isn't one");
	hit.taken.reserve(count);
	for (u16 i = 0; i < count; i++) {
		Taken t;
		pkt >> t.node >> t.content >> t.param2;
		std::istringstream is(pkt.readRawString(shape::CELLS / 8), std::ios::binary);
		t.cells = shape::Shape::deSerializeFine(is).settled();
		hit.taken.push_back(std::move(t));
	}
	return hit;
}

} // namespace breaking::wire
