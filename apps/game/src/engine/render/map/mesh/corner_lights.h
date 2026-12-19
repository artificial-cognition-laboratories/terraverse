// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/engine/platform/base/constants.h"
#include <SColor.h>
#include <array>
#include <cmath>

/*
	A node's ground's corner light, each worked out once (sprint 134): a top or
	side is lit by the air over its cell, at its corner's x and z, so every
	quad meeting at a corner, facing one way, has the same light. Blended once
	a corner each (blendLightColor), it was a sixth of meshing a slope's block,
	its quads many and small. Begun for each node drawn (its light frame's its
	own); off, nothing's kept.
*/
class CornerLights
{
public:
	static constexpr int STEPS = 16; // a node's sixteenths

	void begin() { m_on = true; m_known = {}; }
	void end() { m_on = false; }

	// The light of the corner at node position `at` (BS, from its centre) facing `face` (tile_dirs), from `work()`
	// the first time it's asked this node
	template <class Work>
	video::SColor at(int face, const v3f &at, const Work &work)
	{
		if (!m_on)
			return work();
		const int x = (int)std::lround((at.X / BS + 0.5f) * STEPS), z = (int)std::lround((at.Z / BS + 0.5f) * STEPS);
		if (x < 0 || x > STEPS || z < 0 || z > STEPS)
			return work();
		const int i = (face * (STEPS + 1) + z) * (STEPS + 1) + x;
		if (!m_known[i]) {
			m_light[i] = work();
			m_known[i] = true;
		}
		return m_light[i];
	}

private:
	static constexpr int COUNT = 6 * (STEPS + 1) * (STEPS + 1);
	bool m_on = false;
	std::array<bool, COUNT> m_known{};
	std::array<video::SColor, COUNT> m_light;
};
