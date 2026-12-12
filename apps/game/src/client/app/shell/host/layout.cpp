// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/host/layout.h"
#include "src/client/app/shell/host/debugger.h"
#include <IVideoDriver.h>

namespace shell {

Layout::Layout(Opts opts) : m_driver(opts.driver), m_scale(opts.scale)
{
	const core::dimension2du size = m_driver->getScreenSize();
	viewport.width = size.Width;
	viewport.height = size.Height;
	viewport.scale = m_scale.of(size.Width, size.Height);
	m_window = m_screen = size;
}

Layout::Changed Layout::step(Debugger &debugger, bool ready)
{
	// The device tells the driver when the window changes; any other size it
	// holds is the screen set here, the game's part of the window.
	if (m_driver->getScreenSize() != m_screen)
		m_window = m_driver->getScreenSize();
	if (ready)
		debugger.load(m_window);
	const core::dimension2du screen = debugger.screen(m_window);
	const core::vector2di offset = debugger.offset(m_window);
	if (screen != m_driver->getScreenSize())
		m_driver->OnResize(screen);
	if (offset != m_offset)
		m_driver->setScreenOffset(offset);
	m_screen = screen;
	m_offset = offset;

	const core::dimension2du size = m_driver->getScreenSize();
	const float scale = m_scale.of(size.Width, size.Height);
	Changed changed;
	if (size.Width == viewport.width && size.Height == viewport.height && scale == viewport.scale)
		return changed;
	changed.resized = true;
	changed.zoomed = scale != viewport.scale;
	viewport.width = size.Width;
	viewport.height = size.Height;
	viewport.scale = scale;
	return changed;
}

void Layout::whole(const std::function<void(core::dimension2du window)> &draw)
{
	m_driver->setScreenOffset({ 0, 0 });
	m_driver->OnResize(m_window);
	draw(m_window);
	m_driver->OnResize(m_screen);
	m_driver->setScreenOffset(m_offset);
}

} // namespace shell
