// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/bursts.h"

#include "library/universe/arms/src/ballistics.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/arms/blasts.h"
#include "src/engine/runtime/game/arms/effects.h"
#include "src/engine/runtime/game/arms/shots.h"
#include "src/engine/runtime/game/effects/played.h"
#include "src/engine/runtime/game/magic/reach.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include <cmath>

namespace arms {

namespace {
constexpr float ALIGHT = 1200;    // K: what fire brings what it lands on to
constexpr float BURNS = 6;        // health a body caught in it loses at once
constexpr float EVERY_WAY = 180;  // degrees: a cone that's no cone
}

void Bursts::release(const Burst &b, v3f at, u16 by, v3f facing)
{
	ServerActiveObject *whose = by ? o.world.env->getActiveObject(by) : nullptr;
	// its casing first, from where it was, then the blast that's cut the ground round it
	std::uniform_real_distribution<float> unit(-1, 1);
	for (u16 k = 0; k < b.fragments; k++) {
		v3f d(unit(m_random), unit(m_random), unit(m_random));
		while (d.getLengthSQ() > 1 || d.getLengthSQ() < 1e-4f)
			d = v3f(unit(m_random), unit(m_random), unit(m_random));
		d = b.cone < EVERY_WAY ? ballistics::strayed(facing, b.cone, m_random) : d.normalize();
		o.shots.fire(at, d, b.fragment, whose, Shots::Seen::Unseen);
	}
	if (b.joules > 0)
		o.blasts.release(at, b.joules, by, b.effect ? Blasts::Seen::UNSEEN : Blasts::Seen::PLAIN);
	if (b.fire > 0) {
		const magic::reach::Area area{ .at = at, .dir = v3f(0, 1, 0), .radius = b.fire };
		magic::reach::temper(o.world, area, ALIGHT);
		magic::reach::bodies(o.world, area, 0, { .harm = BURNS, .push = 0, .element = "fire" });
	}
	if (b.effect && o.played)
		o.played->play({ .name = *b.effect, .at = at });
	if (b.sound)
		o.effects.report(*b.sound, at);
}

} // namespace arms
