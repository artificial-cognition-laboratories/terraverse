// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/damage/suffered.h"

#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/network/networkpacket.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"

namespace damage {

namespace {
const char *howOf(const PlayerHPChangeReason &why);
// Where on them it was, when the blow doesn't say: a fall's their legs, a blow by hand their body.
std::string partOf(const PlayerHPChangeReason &why);
}

std::optional<Suffered> suffered(PlayerSAO &who, s32 was, const PlayerHPChangeReason &why)
{
	const s32 now = who.getHP();
	if (now >= was)
		return std::nullopt;
	Suffered s{ .lost = (u16)std::min<s32>(was - now, U16_MAX), .part = partOf(why), .how = howOf(why), .what = why.element.empty() ? why.node : why.element };
	if (why.object && why.object != &who) {
		s.from = why.object->getBasePosition() / BS + v3f(0, 1, 0);
		s.by = why.object->getId();
	} else if (why.type == PlayerHPChangeReason::NODE_DAMAGE) {
		s.from = v3f::from(why.node_pos);
	} else if (why.type == PlayerHPChangeReason::FALL) {
		s.from = who.getBasePosition() / BS - v3f(0, 0.5f, 0);
	}
	return s;
}

namespace wire {

void write(NetworkPacket &pkt, const Suffered &s)
{
	pkt << s.lost << (u8)(s.from ? 1 : 0) << s.from.value_or(v3f(0)) << s.part << s.how << s.what << s.by;
}

Suffered suffered(NetworkPacket &pkt)
{
	Suffered s;
	u8 placed;
	v3f from;
	pkt >> s.lost >> placed >> from >> s.part >> s.how >> s.what >> s.by;
	if (placed)
		s.from = from;
	return s;
}

} // namespace wire

namespace {

const char *howOf(const PlayerHPChangeReason &why)
{
	switch (why.type) {
	case PlayerHPChangeReason::PLAYER_PUNCH: return "struck";
	case PlayerHPChangeReason::FALL: return "fall";
	case PlayerHPChangeReason::NODE_DAMAGE: return "touched";
	case PlayerHPChangeReason::DROWNING: return "drowning";
	default: return why.object ? "struck" : "hurt";
	}
}

std::string partOf(const PlayerHPChangeReason &why)
{
	if (!why.part.empty())
		return why.part;
	if (why.type == PlayerHPChangeReason::FALL)
		return "legs";
	return why.object ? "body" : "";
}

} // namespace

} // namespace damage
