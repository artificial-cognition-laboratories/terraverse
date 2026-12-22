// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/render/map/march/field.h"
#include "src/client/render/map/march/pool.h"
#include <memory>

namespace video { class IVideoDriver; }

namespace march {

/*
	A block's Field on the card (sprint 135): its heights (two 16-bit channels a
	column), looks (a texel a column) and light (a texel a node column) as
	textures, made on the main thread when its mesh is uploaded, and given back
	to the Pool with it (it holds a share: a mesh can outlive the map). Drawn by
	Pass.
*/
class Drawn
{
public:
	static std::unique_ptr<Drawn> upload(const std::shared_ptr<Pool> &pool, const Field &field);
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
	// each part's floor and top (Field::parts), as the shader's spans
	const std::array<float, 2 * PARTS * PARTS> &spans() const { return m_spans; }
	size_t bytes() const;

private:
	explicit Drawn(std::shared_ptr<Pool> pool) : m_pool(std::move(pool)) {}
	std::shared_ptr<Pool> m_pool;
	video::ITexture *m_tiles = nullptr; // (the tiles' own: not ours)
	video::ITexture *m_heights = nullptr, *m_looks = nullptr, *m_light = nullptr;
	core::matrix4 m_place;
	u16 m_low = 0, m_high = 0;
	std::array<float, 2 * PARTS * PARTS> m_spans{};
};

} // namespace march
