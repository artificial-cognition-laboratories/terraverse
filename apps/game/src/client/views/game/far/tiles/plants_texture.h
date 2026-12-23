// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/build/make/surface/terrain.h"
#include <memory>
#include <vector>

namespace video { class IVideoDriver; class ITexture; }

namespace far {

/*
	A far tile's plants on the card, for a shader to paint them by (planet_lit_shader: the Planetarium's tiles, drawn
	without boxes; with boxes they're its shape's rows, Boxes::plants()): TILE × TILE texels, RGBA32F, as paintedPlants
	lays them. Let go of with the tile.
*/
class PlantsTexture
{
public:
	static constexpr size_t BYTES = (size_t)TILE * TILE * 16;

	static std::unique_ptr<PlantsTexture> upload(video::IVideoDriver *driver, const std::vector<float> &plants);
	~PlantsTexture();
	PlantsTexture(const PlantsTexture &) = delete;
	PlantsTexture &operator=(const PlantsTexture &) = delete;

	video::ITexture *texture() const { return m_texture; }

private:
	PlantsTexture(video::IVideoDriver *driver, video::ITexture *texture) : m_driver(driver), m_texture(texture) {}
	video::IVideoDriver *m_driver;
	video::ITexture *m_texture;
};

} // namespace far
