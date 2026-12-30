// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/arms/src/kinds.h"

namespace arms {

namespace {
// Its powder's gas leaves too, and faster: the more of it the faster the shot. A .45's adds an eighth to its bullet's
// momentum, a rifle's two fifths.
constexpr float POWDER = 1 / 1900.f; // of the bullet's momentum, for each m/s it leaves at
}

float recoil(const Gun &gun)
{
	if (gun.recoilless || gun.action == Action::DRAW)
		return 0;
	return gun.shot.mass * gun.shot.speed * gun.pellets * (1 + gun.shot.speed * POWDER) / gun.mass;
}

} // namespace arms
