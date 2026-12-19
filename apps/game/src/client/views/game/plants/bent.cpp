// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/bent.h"
#include "src/engine/platform/base/exceptions.h"
#include <IVideoDriver.h>
#include <string>

namespace plants {

namespace {

std::shared_ptr<video::ITexture> posesFor(video::IVideoDriver *driver, size_t bones, const std::string &name);

} // namespace

Bent::Bent(Catalogue::Held held, video::IVideoDriver *driver, const std::string &name) :
	m_held(std::move(held)),
	m_bend(m_held.made->bones),
	m_poses(posesFor(driver, m_held.made->bones.size(), name)),
	m_texels(m_held.made->bones.size() * 12)
{
	pack(); // (at rest, till its first step's collected: drawn as it stands)
}

void Bent::step(float dt)
{
	m_bend.step(dt, m_bodies);
	const bool resting = m_bend.resting();
	// (at rest a step after another at rest: nothing's moved, its texture stands)
	m_moved = m_moved || !(resting && m_resting);
	m_resting = resting;
}

void Bent::collect()
{
	if (!m_moved)
		return;
	pack();
	m_moved = false;
}

// Each bone's 3×4 pose, a row of three texels (its matrix's rows), to be written at the next draw
void Bent::pack()
{
	const std::vector<flora::bend::Pose> &poses = m_bend.poses();
	for (size_t b = 0; b < poses.size(); b++)
		for (int r = 0; r < 3; r++)
			for (int c = 0; c < 4; c++)
				m_texels[b * 12 + r * 4 + c] = poses[b].m[r][c];
	m_upload = true;
}

void Bent::draw(video::IVideoDriver *driver, video::SMaterial material)
{
	if (m_upload && !m_texels.empty()) {
		m_poses->writeRows(0, (u32)(m_texels.size() / 12), m_texels.data());
		m_upload = false;
	}
	material.setTexture(1, m_poses.get());
	driver->setMaterial(material);
	for (u32 k = 0; k < m_held.mesh->getMeshBufferCount(); k++)
		driver->drawMeshBuffer(m_held.mesh->getMeshBuffer(k));
}

namespace {

// A texture of a plant's poses: three texels a bone, a row each, floats; removed from the driver when let go
std::shared_ptr<video::ITexture> posesFor(video::IVideoDriver *driver, size_t bones, const std::string &name)
{	video::IImage *image = driver->createImage(video::ECF_A32B32G32R32F, core::dimension2du(3, (u32)std::max<size_t>(bones, 1)));
	const bool mipmaps = driver->getTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS);
	driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, false);
	video::ITexture *texture = driver->addTexture(name, image);
	driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, mipmaps);
	image->drop();
	if (!texture)
		throw BaseException("plants: a bent plant's poses' texture couldn't be made");
	return std::shared_ptr<video::ITexture>(texture, [driver](video::ITexture *t) { driver->removeTexture(t); });
}

} // namespace

} // namespace plants
