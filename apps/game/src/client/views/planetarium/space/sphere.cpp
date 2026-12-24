// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/planetarium/space/sphere.h"
#include <cmath>

namespace planetarium {

namespace {
constexpr int LONGITUDES = 48, LATITUDES = 24; // its pieces
}

irr_ptr<scene::SMeshBuffer> unitSphere()
{
	irr_ptr<scene::SMeshBuffer> sphere = make_irr<scene::SMeshBuffer>();
	auto &v = sphere->Vertices->Data;
	auto &ix = sphere->Indices->Data;
	for (int la = 0; la <= LATITUDES; la++)
		for (int lo = 0; lo <= LONGITUDES; lo++) {
			const double phi = M_PI * la / LATITUDES - M_PI / 2, theta = 2 * M_PI * lo / LONGITUDES;
			const v3f p((f32)(std::cos(phi) * std::cos(theta)), (f32)std::sin(phi), (f32)(std::cos(phi) * std::sin(theta)));
			v.emplace_back(p, p, video::SColor(255, 255, 255, 255), v2f(0, 0));
		}
	for (int la = 0; la < LATITUDES; la++)
		for (int lo = 0; lo < LONGITUDES; lo++) {
			const u16 a = (u16)(la * (LONGITUDES + 1) + lo), b = (u16)(a + LONGITUDES + 1);
			ix.insert(ix.end(), { a, b, (u16)(a + 1), (u16)(a + 1), b, (u16)(b + 1) });
		}
	sphere->recalculateBoundingBox();
	return sphere;
}

} // namespace planetarium
