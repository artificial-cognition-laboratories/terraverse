// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/view.h"
#include "src/client/views/game/shadows/dynamicshadowsrender.h"
#include "library/platform/trace/trace.h"
#include "src/engine/platform/util/math/numeric.h"
#include <ISceneManager.h>
#include <IVideoDriver.h>

namespace plants {

namespace {

const float SCAN_EVERY = 0.25f; // s between finding the plants anew (and their light)

} // namespace

View::View(Opts o) :
	scene::ISceneNode(o.smgr->getRootSceneNode(), o.smgr),
	catalogue({ /*shaders*/ o.shaders, /*textures*/ o.textures,
		/*driver*/ o.smgr->getVideoDriver(), /*species*/ o.species, /*leaf_gaps*/ o.leaf_gaps }),
	found({ .ndef = o.ndef, .budget = o.budget, .forests = catalogue.forests() }),
	touch({ /*catalogue*/ catalogue, /*driver*/ o.smgr->getVideoDriver() }),
	draw({ /*catalogue*/ catalogue, /*found*/ found, /*touch*/ touch, /*voxel_pixels*/ o.voxel_pixels, /*budget*/ o.budget }),
	riding({ /*catalogue*/ catalogue, /*ndef*/ o.ndef }),
	aim({ /*found*/ found, /*catalogue*/ catalogue }),
	thicket({ /*found*/ found, /*catalogue*/ catalogue }),
	m_budget(o.budget),
	m_shadows(o.shadows)
{
	setAutomaticCulling(scene::EAC_OFF);
	// (the crowns cast, coarse, from the light: a canopy's shade, sprint 160; and drawn again from above, the canopy
	// over the ground, sprint 162)
	if (m_shadows)
		m_shadows->objects().setCaster({
			/*cast*/ [this](const ObjectShadows::Cast &c) { draw.cast({ /*centre*/ c.centre, /*reach*/ c.reach, /*depth*/ c.depth }); },
			/*again*/ [this](video::E_MATERIAL_TYPE type) { draw.again(type); } });
}

View::~View()
{
	if (m_shadows)
		m_shadows->objects().setCaster({});
}

void View::update(ClientMap &map, v3s16 offset, v3f camera, float range, const std::vector<Body> &bodies,
		std::vector<Riding::Carried> carried, float dtime)
{
	TF_ZONE("Plants update");
	m_frame.map = &map;
	m_frame.offset = offset;
	m_frame.camera = camera;
	m_frame.range = range;
	catalogue.step(dtime, m_budget);
	m_frame.since_scan += dtime;
	if (found.scanning() || m_frame.since_scan >= SCAN_EVERY) {
		if (!found.scanning())
			m_frame.since_scan = 0;
		found.scan(map, camera, range, draw.wholeMost()); // (a share a frame)
	}
	found.step(map, camera);
	// (only the plants a body could reach, or still springing: not all of them, each frame)
	std::vector<v3f> points;
	for (const Body &body : bodies)
		points.push_back(body.feet);
	for (const v3s16 &foot : touch.feet())
		points.push_back(intToFloat(foot, 1));
	touch.step(found.near(points, Touch::BRUSHED), map, offset, bodies, dtime);
	riding.update(std::move(carried), map, offset, camera);
}

void View::OnRegisterSceneNode()
{
	if (IsVisible)
		SceneManager->registerNodeForRendering(this, scene::ESNRP_SOLID);
	ISceneNode::OnRegisterSceneNode();
}

void View::render()
{
	catalogue.shadow(m_shadows ? m_shadows->maps() : shadows::Maps{});
	if (m_frame.map)
		draw.render(SceneManager, *m_frame.map, m_frame.offset, m_frame.camera, m_frame.range);
	riding.render(SceneManager->getVideoDriver());
}

} // namespace plants
