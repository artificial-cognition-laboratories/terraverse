// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/riding.h"

#include "src/client/views/game/plants/place.h"
#include "src/engine/render/map/clientmap.h"
#include "src/engine/render/map/mesh/mapblock_mesh.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/util/math/numeric.h"
#include <algorithm>

namespace plants {

namespace {
// Its voxels to a block (Catalogue::get), by how far off it is: as fine as a crown's made near, coarser away.
s32 grainOf(float away) { return away < 32 ? 8 : away < 96 ? 4 : 2; }
} // namespace

void Riding::update(std::vector<Carried> carried, ClientMap &map, v3s16 offset, v3f camera)
{
	m_drawn.clear();
	for (Carried &c : carried) {
		// (in nodes, the world's: the scene's origin is the camera offset)
		const v3f at = c.foot.getTranslation() / BS + intToFloat(offset, 1);
		// the brightest of a few nodes up it, as a standing crown's
		u16 best = 0;
		u8 brightest = 0;
		for (int k = 0; k < 4; k++) {
			const MapNode n = map.getNode(floatToInt(at + v3f(0, LIGHT_UP * k / 3.f, 0), 1));
			if (n.getContent() == CONTENT_IGNORE)
				continue;
			const u16 light = getInteriorLight(n, 0, o.ndef);
			const u8 bright = std::max(light & 0xFF, light >> 8);
			if (bright >= brightest) {
				brightest = bright;
				best = light;
			}
		}
		m_drawn.push_back({ std::move(c), encode_light(best, 0), (at - camera).getLength() });
	}
}

void Riding::render(video::IVideoDriver *driver)
{
	for (const Drawn &d : m_drawn) {
		scene::IMesh *mesh = o.catalogue.get(d.carried.sprig.forest, d.carried.sprig.id, Catalogue::Kind::Crown,
				grainOf(d.away), d.away);
		if (!mesh)
			continue; // (being made: asked for, it's drawn when it is)
		core::matrix4 scale; // (its foot's axes are units: a node's are BS long)
		scale.setScale(BS);
		video::SMaterial material = o.catalogue.material();
		material.ColorParam = d.light;
		material.BackfaceCulling = !d.carried.sprig.mirror();
		material.FrontfaceCulling = d.carried.sprig.mirror();
		driver->setMaterial(material);
		driver->setTransform(video::ETS_WORLD, d.carried.foot * scale * standing(d.carried.sprig, 0));
		for (u32 k = 0; k < mesh->getMeshBufferCount(); k++)
			driver->drawMeshBuffer(mesh->getMeshBuffer(k));
	}
}

} // namespace plants
