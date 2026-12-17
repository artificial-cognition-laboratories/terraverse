// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <deque>
#include <utility>

namespace objects {

/*
	Where a machine physics moves is drawn (sprint 156): from the last few poses
	the server sent, a moment behind them, so there are two to draw between. Its
	place is eased between them and its turn too, as a quaternion (eased as three
	angles, a tumbling thing wobbles), and past the newest it goes on as it was
	moving, a little way. Poses come as the server sends them (degrees, as an
	object's rotation is), each with when it came (s, any steady clock).
*/
class PoseBuffer
{
public:
	void heard(v3f position, v3f rotation, v3f velocity, double now);
	// Forgotten (it was put somewhere, not moved there: over a seam).
	void clear() { m_poses.clear(); }
	bool empty() const { return m_poses.empty(); }
	// Where it's drawn now, and turned how.
	std::pair<v3f, v3f> at(double now) const;

	static constexpr double LEAST = 0.05, MOST = 0.3; // s behind, at least and at most
	static constexpr double AHEAD = 0.2; // s it goes on past the newest, at most

private:
	struct Pose
	{
		v3f position, rotation, velocity;
		double when;
	};
	std::deque<Pose> m_poses;
	double m_gap = 0.1; // s between poses, as they've come lately
	static constexpr size_t KEPT = 8;
};

} // namespace objects
