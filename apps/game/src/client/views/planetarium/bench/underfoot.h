// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/planetarium/camera.h"
#include <memory>
#include <optional>

namespace terragen { class World; }

namespace planetarium {

/*
	The ground under the point a leaning camera looks at (OrbitCamera::ground): so it looks at the land, not the sea
	under a range, and comes down onto a mountain without going into it. Read from the world model at the width the
	camera sees from there, again only once the camera's moved a share of its height, and eased, so the view doesn't
	jump as it pans over a ridge.
*/
class Underfoot
{
public:
	// Blocks over the sea (never under it: the sea's own surface is the ground there), eased toward the ground
	// at `up` (unit, from the body's centre) over `dt` seconds; seen from `altitude` blocks away. Its own,
	// unchanged, while there's no world yet.
	double at(const std::shared_ptr<const terragen::World> &world, const OrbitCamera::Vec &up, double altitude, double dt);

private:
	double m_ground = 0;            // what's given, eased
	std::optional<double> m_wanted; // what was read last
	OrbitCamera::Vec m_read{};      // where
	double m_readFrom = 0;          // and from how far
};

} // namespace planetarium
