// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <algorithm>
#include <cmath>

/*
	A body on the ground goes up and down the world's sixteenths a step at a time, all at once: drawn where it is,
	its figure jogged at every one. This takes each such step back and lets it go over a moment, so the figure's
	drawn going smoothly up and down; off the ground it's let go of at once (a fall is drawn as it is).
*/
class StepEase
{
public:
	// The body's height now (nodes), a frame on; `grounded`, whether it's on the ground. Nodes to draw it below
	// (or, negative, above) where it is.
	float step(float y, float dt, bool grounded)
	{
		constexpr float LETS_GO = 0.08f, MOST = 0.3f; // s it takes the most of a step back over; nodes at most
		if (m_known && grounded)
			m_lift = std::clamp(m_lift - (y - m_was), -MOST, MOST);
		else
			m_lift = 0;
		m_lift *= std::exp(-dt / LETS_GO);
		m_was = y;
		m_known = true;
		return m_lift;
	}

private:
	float m_was = 0, m_lift = 0;
	bool m_known = false;
};
