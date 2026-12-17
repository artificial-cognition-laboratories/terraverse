// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"

namespace shell {

// What a page's browser is given as its windowless_frame_rate. Only a cap: its frames come when the
// engine asks (external begin frames). Chromium's capturer drops a frame sooner than this after the
// last it kept, so it sits above any rate the engine's paced at (fps_max 80 against 60 lost a frame
// in four); Settle brings back a last one lost past it.
constexpr int PAGE_FRAME_RATE = 240;

/*
	When to ask Chromium for the page as it stands, once it's gone quiet. Its
	capturer drops a frame that comes too soon after the last it kept
	(windowless_frame_rate), and nothing replaces it while the page stays
	still: the last frame of a change, dropped, left the old screen showing
	until the next change (the menu's over the world till Esc). So once the
	page has painted and then gone quiet, one refresh (Invalidate) brings what
	it last drew; the refresh's own paint doesn't ask for another.
*/
class Settle
{
public:
	// Once a frame: how many paints came since the last (Canvas::taken), and
	// the time (trace::now). Whether to ask for a refresh now.
	bool step(u32 paints, u64 now);

private:
	enum class State { Still, Painting, Refreshing };
	State m_state = State::Still;
	u64 m_since = 0; // the last paint's frame, or the refresh asked for
};

} // namespace shell
