// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <vector>

namespace fauna {

/*
	What hangs off a body and follows it (a tail, an ear): a chain of
	segments whose points keep where they were in the world and ease toward
	where they'd hang at rest, the far ones slower. So a tail trails a turn
	and swings back, and nothing in it is animated by hand.
*/
class Chain
{
public:
	struct Opts
	{
		std::vector<float> lengths; // root first
		float stiffness;            // 1/s: how fast the root segment comes to rest
	};
	explicit Chain(Opts opts);

	// Its points, the root's and each segment's end, from `root`, easing toward hanging along `rest`
	// (a unit direction). The first step after reset() is at rest.
	const std::vector<v3f> &step(float dt, v3f root, v3f rest);
	void reset() { m_points.clear(); }

private:
	Opts m_opts;
	std::vector<v3f> m_points;
};

} // namespace fauna
