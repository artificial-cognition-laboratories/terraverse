// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/motion.h"
#include "library/platform/base/constants.h"
#include "src/engine/runtime/state/objects/player.h"
#include <cmath>

namespace arms {

bloom::Motion motionOf(const Player &player)
{
	const v3f speed = player.getSpeed() / BS;
	const bloom::Posture posture = player.control.prone ? bloom::Posture::PRONE
			: player.control.sneak ? bloom::Posture::CROUCHED : bloom::Posture::STANDING;
	return { .along = std::hypot(speed.X, speed.Z), .up = speed.Y, .posture = posture, .sighted = player.control.place };
}

} // namespace arms
