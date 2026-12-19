// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/sim/machines/workshop/across.h"

#include "library/universe/worlds/gen/terra/planet/planet.h"

namespace workshop {

std::optional<double> across(const planet::Atlas &atlas, physics::World &world, physics::World::Id id, const v3d &was)
{
	const v3d now = world.pose(id).position;
	const std::optional<planet::Atlas::Carried> c = atlas.carry(was.X, was.Y, was.Z, now.X, now.Y, now.Z);
	if (!c)
		return std::nullopt;
	world.shift(id, v3d(c->x, c->y, c->z), (float)c->angle);
	return c->angle;
}

} // namespace workshop
