// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/effects/wire.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/network/networkpacket.h"
#include <cmath>

namespace effects_wire {

namespace {
// What each message is, first in its packet: Message's alternatives, in order
enum class Tag : u8 { Define, Play, Move, Stop };
bool finite(v3f v) { return std::isfinite(v.X) && std::isfinite(v.Y) && std::isfinite(v.Z); }
} // namespace

void write(NetworkPacket &pkt, const Message &m)
{
	pkt << u8(m.index());
	std::visit([&](const auto &v) {
		using T = std::decay_t<decltype(v)>;
		if constexpr (std::is_same_v<T, Define>) {
			pkt << v.name;
			pkt.putLongString(v.json);
		} else if constexpr (std::is_same_v<T, Play>) {
			pkt << v.name << v.id << v.at << v.dir << v.velocity << v.seed << v.object << v.length;
		} else if constexpr (std::is_same_v<T, Move>) {
			pkt << v.id << v.at << v.dir << v.velocity;
		} else {
			pkt << v.id;
		}
	}, m);
}

Message read(NetworkPacket &pkt)
{
	u8 tag;
	pkt >> tag;
	switch (Tag(tag)) {
	case Tag::Define: {
		Define d;
		pkt >> d.name;
		d.json = pkt.readLongString();
		return d;
	}
	case Tag::Play: {
		Play p;
		pkt >> p.name >> p.id >> p.at >> p.dir >> p.velocity >> p.seed >> p.object >> p.length;
		if (!finite(p.at) || !finite(p.dir) || !finite(p.velocity) || !std::isfinite(p.length) || p.length < 0 || p.length > 500)
			throw PacketError("an effect played nowhere");
		return p;
	}
	case Tag::Move: {
		Move mv;
		pkt >> mv.id >> mv.at >> mv.dir >> mv.velocity;
		if (!finite(mv.at) || !finite(mv.dir) || !finite(mv.velocity))
			throw PacketError("an effect moved nowhere");
		return mv;
	}
	case Tag::Stop: {
		Stop s;
		pkt >> s.id;
		return s;
	}
	}
	throw PacketError("an effect's message of no kind " + std::to_string(tag));
}

} // namespace effects_wire
