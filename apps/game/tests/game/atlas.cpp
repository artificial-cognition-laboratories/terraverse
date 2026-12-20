// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/game/atlas.h"

#include "src/engine/engine.h"
#include "src/engine/platform/base/exceptions.h"
#include <cmath>

namespace game_test::atlas {

const planet::Atlas &of(engine::World &world)
{
	if (!world.atlas)
		throw BaseException("tests/game: this world isn't an atlas planet");
	return *world.atlas;
}

std::optional<v3s16> node(engine::World &world, double lat, double lon, s64 layer, int body)
{
	const terragen::Atlas &a = of(world).body(body);
	if (layer >= a.params().height)
		return std::nullopt;
	const double r = a.params().radius + layer + 0.5;
	if (r <= 0)
		return std::nullopt; // past the centre
	const planet::Atlas::Cell c(body, a.locate({ r * std::cos(lat) * std::cos(lon), r * std::sin(lat),
			r * std::cos(lat) * std::sin(lon) }));
	const planet::Atlas::Node n = world.pager->node(c, world.uptime); // its tile put in the window
	return v3s16(n.x, n.y, n.z);
}

std::optional<std::pair<double, double>> place(engine::World &world, v3s16 p)
{
	const auto at = of(world).surface({ p.X, p.Y, p.Z });
	if (!at)
		return std::nullopt;
	return std::pair{ std::atan2(at->y, std::hypot(at->x, at->z)), std::atan2(at->z, at->x) };
}

int body(engine::World &world, const std::string &id)
{
	for (size_t b = 0; b < world.bodies.size(); b++)
		if (world.bodies[b].id == id)
			return (int)b;
	throw BaseException("tests/game: this world has no body " + id);
}

} // namespace game_test::atlas
