// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/host/unpainted.h"
#include "src/shared/platform/system/log.h"

namespace shell {

// Ready this long and still no paint: the page's first frame comes within a frame or two of its script.
static constexpr u64 WAIT_NS = 5'000'000'000;

void Unpainted::step(bool ready, bool painted, u64 now)
{
	if (painted || m_said)
		return;
	if (!ready) {
		m_ready_at = 0;
		return;
	}
	if (!m_ready_at)
		m_ready_at = now;
	if (now - m_ready_at < WAIT_NS)
		return;
	m_said = true;
	errorstream << "shell: the page said it was ready " << (now - m_ready_at) / 1'000'000'000
			<< " s ago, but none of it has been painted: Chromium's frames aren't reaching the game (see chromium.log)"
			<< std::endl;
}

} // namespace shell
