// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes.h"
#include <optional>
#include <string>

class NetworkPacket;
class PlayerSAO;
struct PlayerHPChangeReason;

/*
	Damage suffered (sprint 210): a player hurt is told what by, from where and on which part of them, as whoever struck
	is told what it took (dealt.h). What's felt as pain, and what a mind's told of it, both come of this.
*/
namespace damage {

struct Suffered
{
	u16 lost = 0;            // health
	std::optional<v3f> from; // nodes: where what did it is; none when it's nowhere (drowning)
	std::string part;        // "head", "body", "legs"; "" when it's all of them
	std::string how;         // "struck", "fall", "touched" (a block that hurts), "drowning" or "hurt"
	std::string what;        // the block's name, or the element of it ("fire"); "" for neither
	u16 by = 0;              // the object that did it; 0: none
};

// `who` went from `was` to the health they have now for `why`. None: it isn't less.
std::optional<Suffered> suffered(PlayerSAO &who, s32 was, const PlayerHPChangeReason &why);

// TOCLIENT_HURT
namespace wire {
void write(NetworkPacket &pkt, const Suffered &s);
Suffered suffered(NetworkPacket &pkt);
}

} // namespace damage
