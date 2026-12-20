// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/shadows/canopy.h"
#include "src/client/render/shaders/shader.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include <cmath>

namespace {

// Tuning: what's round the eye that the sky's taken from
constexpr u32 SIDE = 256;            // texels a side
constexpr float HALF = 40.f * BS;    // scene units from the centre to its side (a texel's ~0.3 of a block)
constexpr float DEEP = 120.f * BS;   // scene units over and under the centre a crown's counted

core::matrix4 fromAbove(float cx, float cy, float cz);

} // namespace

Canopy::Canopy(Opts o) : m_driver(o.driver), m_shaders(o.shaders) {}

Canopy::~Canopy()
{
	if (m_map)
		m_driver->removeTexture(m_map);
}

void Canopy::draw(v3f centre, const std::function<void(video::E_MATERIAL_TYPE)> &crowns)
{
	// (made at the first: the shaders aren't there when the shadows are)
	if (m_type == video::EMT_INVALID) {
		const u32 shader = m_shaders->getShader("canopy", {}, video::EMT_SOLID);
		m_type = m_shaders->instanced(m_shaders->getShaderInfo(shader).material);
		m_map = m_driver->addRenderTargetTexture(core::dimension2du(SIDE, SIDE), "canopy", video::ECF_R32F);
		if (!m_map)
			throw BaseException("canopy: the driver made no map to draw it in");
	}
	// (its texels held to a grid: moving, a crown's edge doesn't crawl)
	const float texel = 2 * HALF / SIDE;
	const float cx = std::floor(centre.X / texel) * texel, cz = std::floor(centre.Z / texel) * texel;
	m_driver->setRenderTarget(m_map, true, true, video::SColor(0, 0, 0, 0));
	m_driver->setTransform(video::ETS_VIEW, core::matrix4());
	m_driver->setTransform(video::ETS_PROJECTION, fromAbove(cx, centre.Y, cz));
	crowns(m_type);
	m_driver->setRenderTarget(0, false, false);
	m_place = { cx - HALF, cz - HALF, 1.f / (2 * HALF), 1.f };
	m_drawn = true;
}

namespace {

// The scene's x and z to the map's (−1..1 over its width), and its height to depth, the highest nearest: what's drawn
// in a texel is the highest crown over it. Irrlicht's matrices are column-major (M[12..14] the translation).
core::matrix4 fromAbove(float cx, float cy, float cz)
{
	core::matrix4 m(core::matrix4::EM4CONST_NOTHING);
	float *p = m.pointer();
	std::fill(p, p + 16, 0.f);
	p[0] = 1 / HALF;   // x: from x
	p[12] = -cx / HALF;
	p[9] = 1 / HALF;   // y: from z
	p[13] = -cz / HALF;
	p[6] = -1 / DEEP;  // depth: from the height, down
	p[14] = cy / DEEP;
	p[15] = 1;
	return m;
}

} // namespace
