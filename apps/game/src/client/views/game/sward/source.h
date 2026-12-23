// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <array>

namespace scene { class IMesh; }
class NearHeld;

namespace sward {

/*
	Where a Gpu's meshes come from (2026-12-23): each kind of tuft's at each of the three details, finest first, kept in
	the driver's near arena. Two: the grass's, from the plant catalogue (Catalogued), and the small plants', from their
	sprites (Sprites). Asked a few times a second, on the main thread.
*/
class Source
{
public:
	virtual ~Source() = default;
	// A kind's meshes at each detail (none where it has none yet), its nearest tuft `away` nodes off
	virtual std::array<scene::IMesh *, 3> meshes(u32 forest, u32 id, float away) = 0;
	// A mesh meshes() handed out, as it lies in the near arena (none: not there yet)
	virtual const NearHeld *near(const scene::IMesh *mesh) const = 0;
	// Changes whenever a mesh handed out may be gone
	virtual u64 generation() const = 0;
	// The details (bit 0: the finest) whose mesh is a quad the GPU turns to face the eye, about up
	virtual u32 facing() const { return 0; }
};

} // namespace sward
