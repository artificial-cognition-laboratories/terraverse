// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/render/map/march/field.h"
#include <memory>

namespace video { class IVideoDriver; }

namespace march {

/*
	A block's Field on the card (sprint 135): its heights (two 16-bit channels a
	column), looks (a texel a column) and light (a texel a node column) as
	textures, made on the main thread when its mesh is uploaded, and let go of
	with it. Drawn by Pass.
*/
class Drawn
{
public:
	static std::unique_ptr<Drawn> upload(video::IVideoDriver *driver, const Field &field);
	~Drawn();
	Drawn(const Drawn &) = delete;
	Drawn &operator=(const Drawn &) = delete;

	video::ITexture *tiles() const { return m_tiles; }
	video::ITexture *heights() const { return m_heights; }
	video::ITexture *looks() const { return m_looks; }
	video::ITexture *light() const { return m_light; }
	const core::matrix4 &place() const { return m_place; }
	// the box's floor and top, sixteenths over the block's floor (Field::low, high)
	u16 low() const { return m_low; }
	u16 high() const { return m_high; }
	size_t bytes() const;

private:
	explicit Drawn(video::IVideoDriver *driver) : m_driver(driver) {}
	video::IVideoDriver *m_driver;
	video::ITexture *m_tiles = nullptr; // (the tiles' own: not ours)
	video::ITexture *m_heights = nullptr, *m_looks = nullptr, *m_light = nullptr;
	core::matrix4 m_place;
	u16 m_low = 0, m_high = 0;
};

} // namespace march
