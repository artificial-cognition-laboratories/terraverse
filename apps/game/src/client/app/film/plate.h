// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/film/exposure.h"

namespace video { class ITexture; class IVideoDriver; }

namespace film {

// A finished frame put back on the screen, for the page to be drawn over: its glass frosts what's under it
class Plate
{
public:
	void lay(video::IVideoDriver *driver, const Picture &picture); // onto the card
	void draw(video::IVideoDriver *driver) const;

private:
	video::ITexture *m_texture = nullptr; // the driver's; remade when the size changes
};

} // namespace film
