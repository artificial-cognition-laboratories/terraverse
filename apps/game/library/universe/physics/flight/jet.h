// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

/*
	A jet engine (sprint 144): what it throws back out of its nozzle it takes in at its mouth, so
	it pushes about as hard at any pace (unlike a propeller, whose pull falls away as it goes
	faster), by how much air it can swallow: half as hard where the air's half as dense, nothing
	where there's none. It doesn't answer its throttle at once: it spools up and down over a few
	seconds. Its fuel isn't burnt here (there's no combustion yet): it's given, as an engine's
	power is.
*/
namespace physics::jet {

constexpr float SEA_LEVEL = 1.225f; // kg/m³: the air a jet's rated in

// How hard it pushes (N): `rated` at full throttle in sea level's air, `spool` (0..1) how far
// it's spun up, in air of `density` (kg/m³).
float thrust(float rated, float spool, float density);

// How far it's spun up after `dt` (s), from `spool` toward `throttle` (0..1).
float spooled(float spool, float throttle, float dt);

} // namespace physics::jet
