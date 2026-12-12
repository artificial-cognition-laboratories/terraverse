// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/host/settle.h"

namespace shell {

// Quiet this long after a paint: the page has stopped changing (a frame or
// two of the slowest engine rate it's paced by, 30 fps).
static constexpr u64 QUIET_NS = 70'000'000;
// A refresh whose paint never came (refused, or the page closing): given up.
static constexpr u64 REFRESH_NS = 500'000'000;

bool Settle::step(u32 paints, u64 now)
{
	switch (m_state) {
	case State::Still:
		if (paints > 0) {
			m_state = State::Painting;
			m_since = now;
		}
		return false;
	case State::Painting:
		if (paints > 0) {
			m_since = now;
			return false;
		}
		if (now - m_since < QUIET_NS)
			return false;
		m_state = State::Refreshing;
		m_since = now;
		return true;
	case State::Refreshing:
		// (its paint: the page as it stands, so still; a change after shows by its own paints)
		if (paints > 0 || now - m_since > REFRESH_NS)
			m_state = State::Still;
		return false;
	}
	return false;
}

} // namespace shell
