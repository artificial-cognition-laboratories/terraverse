// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"

class Client;

namespace arms {

/*
	Where a shot or a spell goes (sprint 191): from the muzzle of what the body holds, as it's drawn (the far end
	of the gun or staff in its hand), toward whatever's under the crosshair. In first person the eye's behind the
	crosshair and either would do; over the shoulder the camera isn't where the gun is, and a shot sent along the
	camera's direction from the head misses what the crosshair's on by the camera's offset.
*/
class Sight
{
public:
	struct Opts
	{
		Client &client;
	};
	explicit Sight(Opts o) : o(o) {}

	static constexpr float RANGE = 200; // nodes looked along for what's under the crosshair

	struct Aim
	{
		v3f from;  // nodes: where it leaves
		v3f dir;   // unit
	};
	// From the camera at `eye` (BS, the world's) looking along `look` (unit).
	Aim of(v3f eye, v3f look, v3s16 camera_offset) const;

private:
	Opts o;
};

} // namespace arms
