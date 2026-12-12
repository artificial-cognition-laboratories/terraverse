// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/host/client.h"
#include "src/client/app/shell/host/ui_scale.h"
#include <dimension2d.h>
#include <functional>
#include <vector2d.h>

namespace video { class IVideoDriver; }

namespace shell {

class Debugger;

/*
	Where the game and the page sit in the window: the game's part beside the
	debugger's panel (the driver's screen), and the page over it at the
	player's scale (Viewport, which Chromium reads). Kept in step once a frame.
*/
class Layout
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
		UiScale::Opts scale;
	};
	explicit Layout(Opts opts);

	// What the page has to be told after a step.
	struct Changed
	{
		bool resized = false; // its size or its zoom (WasResized)
		bool zoomed = false;  // its zoom (SetZoomLevel)
	};
	// Once a frame, before anything's drawn: the window as the driver last had it, the
	// debugger's panel taken from it (and loaded, once `ready`), the page sized to what's left.
	Changed step(Debugger &debugger, bool ready);
	// `draw` given the whole window (the debugger's panel), then the game's part back.
	void whole(const std::function<void(core::dimension2du window)> &draw);
	core::dimension2du window() const { return m_window; }
	// The player's multiplier on the page's size: from the next step.
	void choose(float chosen) { m_scale.choose(chosen); }
	float scale() const { return viewport.scale; }

	Viewport viewport; // the page's, in device pixels (Chromium's thread reads it)

private:
	video::IVideoDriver *m_driver;
	UiScale m_scale;
	core::dimension2du m_window, m_screen;
	core::vector2di m_offset;
};

} // namespace shell
