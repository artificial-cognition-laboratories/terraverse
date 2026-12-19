// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/planetarium/bench/core.h"
#include "src/engine/platform/base/constants.h"
#include <CMeshBuffer.h>
#include <IVideoDriver.h>
#include <cmath>

namespace planetarium {

namespace {

constexpr int AROUND = 96, ACROSS = 48;
// blocks under the sea: below its surface, which the tiles draw, wherever it's drawn coarsely
constexpr double UNDER = 8;
const video::SColor MAGENTA(255, 255, 0, 255);

} // namespace

Core::Core() : m_sphere(make_irr<scene::SMeshBuffer>())
{
	auto &v = m_sphere->Vertices->Data;
	auto &ix = m_sphere->Indices->Data;
	for (int b = 0; b <= ACROSS; b++)
		for (int a = 0; a <= AROUND; a++) {
			const double lon = 2 * M_PI * a / AROUND, lat = M_PI / 2 - M_PI * b / ACROSS;
			const v3f p((f32)(std::cos(lat) * std::cos(lon)), (f32)std::sin(lat), (f32)(std::cos(lat) * std::sin(lon)));
			v.emplace_back(p, p, MAGENTA, v2f(0, 0));
		}
	for (int b = 0; b < ACROSS; b++)
		for (int a = 0; a < AROUND; a++) {
			const u16 p = (u16)(b * (AROUND + 1) + a), q = (u16)(p + AROUND + 1);
			ix.insert(ix.end(), { p, (u16)(p + 1), q, (u16)(p + 1), (u16)(q + 1), q });
		}
	m_sphere->recalculateBoundingBox();
	m_sphere->setHardwareMappingHint(scene::EHM_STATIC);
}

void Core::draw(video::IVideoDriver *driver, const video::SMaterial &land, double sea, const v3f &centre)
{
	core::matrix4 world;
	world.setScale((f32)((sea - UNDER) * BS));
	world.setTranslation(centre);
	driver->setTransform(video::ETS_WORLD, world);
	driver->setMaterial(land);
	driver->drawMeshBuffer(m_sphere.get());
}

} // namespace planetarium
