// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/render/map/march/pool.h"
#include "src/engine/render/map/march/field.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include <IVideoDriver.h>
#include <string>

namespace march {

namespace {

struct Shape
{
	const char *name;
	video::ECOLOR_FORMAT format;
	u32 w, h;
};
// each kind's shape (Field's: heights two 16-bit channels a column, looks a texel a column, light a texel a node column)
constexpr std::array<Shape, 3> SHAPES{ {
	{ "heights", video::ECF_R16G16, ATLAS_W, ATLAS_H },
	{ "looks", video::ECF_A8R8G8B8, ATLAS_W, ATLAS_H },
	{ "light", video::ECF_A8R8G8B8, MAP_BLOCKSIZE, MAP_BLOCKSIZE },
} };
constexpr size_t SPARE = 2048; // a kind's kept past this are deleted (a few thousand blocks are meshed at most)

} // namespace

Pool::Pool(video::IVideoDriver *driver) : m_driver(driver) {}

Pool::~Pool()
{
	for (auto &spare : m_spare)
		for (video::ITexture *t : spare)
			m_driver->removeTexture(t);
}

video::ITexture *Pool::take(Kind kind, const void *data)
{
	const Shape &s = SHAPES[(size_t)kind];
	std::vector<video::ITexture *> &spare = m_spare[(size_t)kind];
	if (!spare.empty()) {
		video::ITexture *t = spare.back();
		spare.pop_back();
		t->writeRows(0, s.h, data);
		return t;
	}
	video::IImage *image = m_driver->createImageFromData(s.format, { s.w, s.h }, const_cast<void *>(data), false, false);
	// (read texel by texel: no mipmaps)
	const bool mipmaps = m_driver->getTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS);
	m_driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, false);
	video::ITexture *t = m_driver->addTexture(std::string("march:") + s.name + ":" + std::to_string(m_named++), image);
	m_driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, mipmaps);
	image->drop();
	if (!t)
		throw BaseException(std::string("march: could not make the ground's ") + s.name + " texture");
	return t;
}

void Pool::give(Kind kind, video::ITexture *texture)
{
	std::vector<video::ITexture *> &spare = m_spare[(size_t)kind];
	if (spare.size() >= SPARE)
		m_driver->removeTexture(texture);
	else
		spare.push_back(texture);
}

} // namespace march
