// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <string>

namespace film {

/*
	Whether what the camera sees has all come: read from the last frame's own counters (as
	boot::Watch reads them, for a world's start). A frame with nothing arriving, waiting to be meshed
	or sent to the card, and every far tile it wants built, is one to keep.
*/
class Quiet
{
public:
	// Once a frame, of the frame before. Whether nothing in it was still on its way
	// (`planet`: there's a far view to wait for; flat land has none)
	bool step(bool planet);
	// what the last look found still on its way, for the log
	const std::string &why() const { return m_why; }

private:
	u64 m_frame = 0; // the last read
	std::string m_why;
	double m_decode = 0, m_mesh = 0, m_drawn = 0, m_chosen = 0;
};

} // namespace film
