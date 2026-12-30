// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/film/plate.h"
#include "src/engine/platform/base/exceptions.h"
#include <IVideoDriver.h>
#include <ITexture.h>

namespace film {

void Plate::lay(video::IVideoDriver *driver, const Picture &picture)
{
	const core::dimension2du size = picture.size;
	if (!m_texture || m_texture->getOriginalSize() != size) {
		if (m_texture)
			driver->removeTexture(m_texture);
		m_texture = driver->addTexture(size, "film_plate", video::ECF_A8R8G8B8);
	}
	u32 *to = m_texture ? static_cast<u32 *>(m_texture->lock(video::ETLM_WRITE_ONLY)) : nullptr;
	if (!to)
		throw BaseException("film: the graphics card wouldn't take the frame back");
	const u32 pitch = m_texture->getPitch() / 4;
	for (u32 y = 0; y < size.Height; y++) {
		const u8 *from = picture.at(0, y);
		for (u32 x = 0; x < size.Width; x++, from += 3)
			to[(size_t)y * pitch + x] = 0xFF000000u | from[0] << 16 | from[1] << 8 | from[2];
	}
	m_texture->unlock();
}

void Plate::draw(video::IVideoDriver *driver) const
{
	driver->draw2DImage(m_texture, core::position2di(0, 0));
}

} // namespace film
