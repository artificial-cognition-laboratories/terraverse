// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/budget.h"
#include "src/client/world/frame/budget.h"

namespace far {

namespace {

// ms a frame for each kind of work (a frame at 60 fps is 16.7), by Budget::Work, where there's no frame's budget to
// say what's spare (the Planetarium). In a game the frame's slack is the limit (sprint 158: at 1.5 ms a world's
// start took a second to install a horizon already on disk, while the frame stood idle)
constexpr double LIMIT_MS[] = {
	1.5, // Install: at 3, installs ran to 10 ms a frame
	2,   // Paint
};
static_assert(sizeof(LIMIT_MS) / sizeof(LIMIT_MS[0]) == (size_t)Budget::Work::Count);

constexpr double LEARN = 0.2; // how much the last one moves what one usually costs
// frames a kind of work may wait for the frame's room before one's done anyway (sprint 138: one a frame always, a
// 10 ms tile landed on frames already full)
constexpr int WAIT_MOST = 3;
// its name in the frame's budget, by Budget::Work
const std::string NAMES[] = { "far tiles installed", "far tiles painted" };

} // namespace

void Budget::frame()
{
	for (Kind &k : m_kinds) {
		k.waited = k.spent > 0 ? 0 : k.waited + 1;
		k.spent = 0;
	}
}

bool Budget::room(Work work) const
{
	const Kind &k = m_kinds[(size_t)work];
	if (k.spent == 0) // (the first: if the frame has room, or it's waited long enough)
		return !m_shared || k.waited >= WAIT_MOST || m_shared->room((u64)(k.usual * 1000));
	if (m_shared)
		return m_shared->room((u64)(k.usual * 1000));
	return k.spent + k.usual <= LIMIT_MS[(size_t)work];
}

void Budget::spent(Work work, double ms)
{
	Kind &k = m_kinds[(size_t)work];
	k.spent += ms;
	k.usual = k.usual == 0 ? ms : k.usual + (ms - k.usual) * LEARN;
	if (m_shared)
		m_shared->charge(NAMES[(size_t)work], (u64)(ms * 1000));
}

} // namespace far
