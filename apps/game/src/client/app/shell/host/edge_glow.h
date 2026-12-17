// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <dimension2d.h>
#include <rect.h>
#include <memory>

namespace shell {

/*
	The debugger's glass: the game's colours where it meets the panel, glowing
	into it. Nothing of the game is under the panel (debugger.h), so rather than
	frost a frame it reads the strip of game along the edge it's docked to,
	averages it into a few dozen colours, eases them from frame to frame (turning
	the camera drifts the glow, never flickers it), caps them to a tint, and draws
	them over the panel, strongest at that edge: the whole panel tinted, as the world tints the hotbar.

	On the main thread, in the engine's context, once the frame is drawn. A GL
	that can't copy its frame turns it off once, saying why: the panel is then
	the night alone.
*/
class EdgeGlow
{
public:
	enum class Side { Right, Bottom };

	EdgeGlow();
	~EdgeGlow();
	EdgeGlow(const EdgeGlow &) = delete;
	EdgeGlow &operator=(const EdgeGlow &) = delete;

	// Over the night under a panel at `panel` (the window's pixels, from its top-left), docked
	// on `side`, the game beside it drawn into the window's whole framebuffer.
	void draw(core::dimension2du window, core::recti panel, Side side);

private:
	struct Impl; // (the GL's names stay in the .cpp)
	std::unique_ptr<Impl> m;
};

} // namespace shell
