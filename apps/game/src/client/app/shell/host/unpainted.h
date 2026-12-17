// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"

namespace shell {

/*
	Says so when the page has announced itself but none of it has been
	painted: Chromium's GPU process can't hand over its frames (a headless
	Xwayland with no shared buffers, 2026-12-11), and the screen just stays
	empty with nothing in the log.
*/
class Unpainted
{
public:
	// Once a frame: whether the page has said it's ready, whether anything
	// of it has been drawn, and the time (trace::now).
	void step(bool ready, bool painted, u64 now);

private:
	u64 m_ready_at = 0;
	bool m_said = false;
};

} // namespace shell
