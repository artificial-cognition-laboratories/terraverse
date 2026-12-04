// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

namespace physics {

// How hard a propeller pulls (N) given `power` (W) through it, the air coming at it at `pace`
// (m/s along its axis, + from ahead), the air's `density` (kg/m³), and its `radius` (m). By
// momentum: what it throws back through its disc carries the power, so it pulls hardest
// standing, less the faster it goes, and not at all with no air.
float thrust(float power, float pace, float density, float radius);

} // namespace physics
