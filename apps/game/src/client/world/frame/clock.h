// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include "src/engine/platform/system/porting.h"
#include <algorithm>
#include <optional>

namespace frame {

/*
	What time it is for what's drawn (sprint 207): the wall's in play, and the film's own while one's
	shot, when a frame is a length of time however long it takes to make. What's paced or measured
	(a budget, a timeout, a key held) reads the wall's itself. It never goes back. The main thread's.
*/
class Clock
{
public:
	u64 ms() const { return m_held ? *m_held : wall() + m_ahead; }
	// It's `at` ms until told again: never before what it's been
	void hold(u64 at) { m_held = std::max(at, ms()); }
	// It runs on with the wall's from where it is
	void release()
	{
		if (!m_held)
			return;
		m_ahead = *m_held - std::min(*m_held, wall());
		m_held.reset();
	}

private:
	u64 wall() const { return porting::getTimeMs() - m_started; }
	const u64 m_started = porting::getTimeMs(); // (counted from the game's start, so a film's hours are always ahead)
	std::optional<u64> m_held;
	u64 m_ahead = 0;
};

} // namespace frame
