// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/march/drawn.h"
#include "src/shared/base/exceptions.h"
#include <IVideoDriver.h>
#include <atomic>
#include <string>

namespace march {

namespace {
// each texture's name: the driver keeps them by it
std::string named(const char *what)
{
	static std::atomic<u64> next{ 0 };
	return std::string("march:") + what + ":" + std::to_string(next++);
}

video::ITexture *made(video::IVideoDriver *driver, const char *what, video::ECOLOR_FORMAT format, u32 w, u32 h, const void *data)
{
	video::IImage *image = driver->createImageFromData(format, { w, h }, const_cast<void *>(data), false, false);
	video::ITexture *t = driver->addTexture(named(what), image);
	image->drop();
	if (!t)
		throw BaseException(std::string("march: could not make the ground's ") + what + " texture");
	return t;
}
} // namespace

std::unique_ptr<Drawn> Drawn::upload(video::IVideoDriver *driver, const Field &field)
{
	std::unique_ptr<Drawn> d(new Drawn(driver));
	// (read texel by texel: no mipmaps)
	const bool mipmaps = driver->getTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS);
	driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, false);
	d->m_heights = made(driver, "heights", video::ECF_R16G16, ATLAS_W, ATLAS_H, field.heights.data());
	d->m_looks = made(driver, "looks", video::ECF_A8R8G8B8, ATLAS_W, ATLAS_H, field.looks.data());
	d->m_light = made(driver, "light", video::ECF_A8R8G8B8, MAP_BLOCKSIZE, MAP_BLOCKSIZE, field.light.data());
	driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, mipmaps);
	d->m_tiles = field.tiles;
	d->m_place = field.place;
	d->m_low = field.low;
	d->m_high = field.high;
	return d;
}

Drawn::~Drawn()
{
	for (video::ITexture *t : { m_heights, m_looks, m_light })
		if (t)
			m_driver->removeTexture(t);
}

size_t Drawn::bytes() const
{
	return (size_t)ATLAS_W * ATLAS_H * 8 + (size_t)MAP_BLOCKSIZE * MAP_BLOCKSIZE * 4;
}

} // namespace march
