// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/breaking/view.h"

#include "src/client/render/map/clientmap.h"
#include "src/client/render/textures/texturesource.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/light/light.h"
#include "src/engine/platform/util/math/numeric.h"
#include <ISceneManager.h>
#include <IVideoDriver.h>
#include <quaternion.h>

namespace breaking {

namespace {
constexpr int S = shape::STEPS;
// Each face of a cube: its normal, its four corners (of the unit cube's eight, bit 0 x, 1 y, 2 z), and its shade
// (unlit: the sky's from above, as the map's own faces are)
struct Face
{
	v3f normal;
	int corners[4];
	float shade;
};
constexpr Face FACES[6] = {
	{ { 0, 1, 0 }, { 2, 6, 7, 3 }, 1.f },   { { 0, -1, 0 }, { 0, 1, 5, 4 }, 0.5f },
	{ { 1, 0, 0 }, { 1, 3, 7, 5 }, 0.8f },  { { -1, 0, 0 }, { 0, 4, 6, 2 }, 0.8f },
	{ { 0, 0, 1 }, { 4, 5, 7, 6 }, 0.65f }, { { 0, 0, -1 }, { 0, 2, 3, 1 }, 0.65f },
};
} // namespace

View::View(Opts o) :
	scene::ISceneNode(o.smgr->getRootSceneNode(), o.smgr),
	looks({ /*ndef*/ o.ndef, /*textures*/ o.textures }),
	chips({ /*solid*/ [this](v3s32 cell) { return solid(cell); },
		/*colour*/ [this](content_t content, u8 param2, v3s16 in) { return looks.of(content, param2, in); },
		/*most*/ MOST, /*seed*/ 155 }),
	m_ndef(o.ndef),
	m_buffer(make_irr<scene::SMeshBuffer>())
{
	video::SMaterial &m = m_buffer->getMaterial();
	m.FogEnable = true;
	m.BackfaceCulling = false; // (tiny, and seen from every side as they tumble)
	m.MaterialType = video::EMT_SOLID;
	m.setTexture(0, o.textures->getTexture("[fill:1x1:#ffffff")); // (the colour's each vertex's)
	m_buffer->setHardwareMappingHint(scene::EHM_STREAM);
}

void View::update(const std::vector<Hit> &hits, ClientMap &map, v3s16 offset, u32 daynight, float dtime)
{
	m_map = &map;
	for (const Hit &hit : hits)
		chips.add(hit);
	chips.step(dtime);
	mesh(offset, daynight);
}

void View::OnRegisterSceneNode()
{
	if (IsVisible && m_buffer->getIndexCount())
		SceneManager->registerNodeForRendering(this, scene::ESNRP_SOLID);
	ISceneNode::OnRegisterSceneNode();
}

void View::render()
{
	video::IVideoDriver *driver = SceneManager->getVideoDriver();
	driver->setTransform(video::ETS_WORLD, core::matrix4());
	driver->setMaterial(m_buffer->getMaterial());
	driver->drawMeshBuffer(m_buffer.get());
}

bool View::solid(v3s32 cell) const
{
	const v3s16 node((s16)std::floor(cell.X / (float)S), (s16)std::floor(cell.Y / (float)S), (s16)std::floor(cell.Z / (float)S));
	bool valid;
	const MapNode n = m_map->getNode(node, &valid);
	if (!valid || n.getContent() == CONTENT_IGNORE || !m_ndef->get(n).walkable)
		return false;
	const shape::Shape *cut = m_map->getShape(node);
	return !cut || cut->has(v3s16((s16)(cell.X - node.X * S), (s16)(cell.Y - node.Y * S), (s16)(cell.Z - node.Z * S)));
}

void View::mesh(v3s16 offset, u32 daynight)
{
	scene::SMeshBuffer &b = *m_buffer;
	b.Vertices->Data.clear();
	b.Indices->Data.clear();
	const v3f origin = intToFloat(offset, BS);
	for (const Chips::Chip &c : chips.all()) {
		const float half = c.size * Chips::shown(c) * 0.5f * BS;
		if (half <= 0)
			continue;
		// lit by the light where it is, as a particle is
		bool valid;
		const v3s16 at = floatToInt(c.at * BS, BS);
		const MapNode n = m_map->getNode(at, &valid);
		const u8 light = decode_light(valid ? n.getLightBlend(daynight, m_ndef->getLightingFlags(n))
											: blend_light(daynight, LIGHT_SUN, 0));
		core::quaternion turn;
		turn.fromAngleAxis(c.turn * core::DEGTORAD, c.axis);
		v3f corners[8];
		for (int i = 0; i < 8; i++)
			corners[i] = c.at * BS - origin + turn * (v3f(i & 1 ? 1 : -1, i & 2 ? 1 : -1, i & 4 ? 1 : -1) * half);
		for (const Face &f : FACES) {
			const float bright = light / 255.f * f.shade;
			const video::SColor colour(255, (u32)(c.colour.getRed() * bright), (u32)(c.colour.getGreen() * bright),
					(u32)(c.colour.getBlue() * bright));
			const u16 first = (u16)b.Vertices->Data.size();
			const v3f normal = turn * f.normal;
			for (int k : f.corners)
				b.Vertices->Data.emplace_back(corners[k], normal, colour, v2f(0, 0));
			for (u16 i : { 0, 1, 2, 0, 2, 3 })
				b.Indices->Data.push_back(first + i);
		}
	}
	b.setDirty();
	b.recalculateBoundingBox();
}

} // namespace breaking
