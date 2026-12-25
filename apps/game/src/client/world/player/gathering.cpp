// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/gathering.h"

bool Gathering::step(float dtime, bool down)
{
	if (!down) {
		m_down = 0;
		m_asked = -1;
		return false;
	}
	m_down += dtime;
	if (m_down < HOLD || (m_asked >= 0 && m_down - m_asked < EVERY))
		return false;
	m_asked = m_down;
	return true;
}
