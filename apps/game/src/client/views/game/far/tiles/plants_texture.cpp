// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/plants_texture.h"
#include "src/engine/platform/base/exceptions.h"
#include <IVideoDriver.h>
#include <atomic>
#include <string>

namespace far {

std::unique_ptr<PlantsTexture> PlantsTexture::upload(video::IVideoDriver *driver, const std::vector<float> &plants)
{
	if (plants.size() != (size_t)TILE * TILE * 4)
		throw BaseException("far: a tile's painted plants are TILE × TILE cells of four (paintedPlants)");
	// each its own name: the driver keeps them by it
	static std::atomic<u64> next{ 0 };
	const std::string name = "far plants:" + std::to_string(next++);
	// (read texel by texel: no mipmaps)
	const bool mipmaps = driver->getTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS);
	driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, false);
	video::IImage *image = driver->createImageFromData(video::ECF_A32B32G32R32F, { (u32)TILE, (u32)TILE }, const_cast<float *>(plants.data()), false, false);
	video::ITexture *texture = driver->addTexture(name, image);
	image->drop();
	driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, mipmaps);
	if (!texture)
		throw BaseException("far: could not make a tile's plants texture");
	return std::unique_ptr<PlantsTexture>(new PlantsTexture(driver, texture));
}

PlantsTexture::~PlantsTexture()
{
	m_driver->removeTexture(m_texture);
}

} // namespace far
