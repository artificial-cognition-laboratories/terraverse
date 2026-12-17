// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstddef>
#include <vector>

namespace physics {

// Engines through a gearbox that changes itself (sprint 142): how hard they push at a pace.
// Ours, not Jolt's: its engine never drops below idle, and its clutch spun the wheels from a stop.
class Powertrain
{
public:
	struct Opts
	{
		float power;              // W
		std::vector<float> gears; // m/s each reaches at the engine's most revs, the first lowest
	};
	explicit Powertrain(Opts opts);

	// The push at the wheels' rims, all told (N, + ahead), `rim` how fast they turn (m/s there).
	float step(float throttle, float rim, float dt);

private:
	Opts o;
	size_t m_gear = 0;
	float m_changing = 0; // s till the gear's in
};

} // namespace physics
