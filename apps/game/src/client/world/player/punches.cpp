// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/punches.h"

bool Punches::ask(bool pressed, bool held, float interval)
{
	m_wanted = m_wanted || pressed;
	if (!(m_wanted || held) || m_since < interval)
		return false;
	m_since = 0;
	m_wanted = false;
	m_thrown = true;
	return true;
}

bool Punches::takeThrown()
{
	const bool thrown = m_thrown;
	m_thrown = false;
	return thrown;
}
