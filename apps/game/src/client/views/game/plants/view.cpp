// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/view.h"
#include "library/trace/trace.h"
#include <ISceneManager.h>
#include <IVideoDriver.h>

namespace plants {

namespace {

const float SCAN_EVERY = 0.25f; // s between finding the plants anew (and their light)

} // namespace

View::View(Opts o) :
	scene::ISceneNode(o.smgr->getRootSceneNode(), o.smgr),
	catalogue({ /*shaders*/ o.shaders, /*textures*/ o.textures,
		/*driver*/ o.smgr->getVideoDriver() }),
	found({ /*ndef*/ o.ndef }),
	touch({ /*catalogue*/ catalogue, /*driver*/ o.smgr->getVideoDriver() }),
	draw({ /*catalogue*/ catalogue, /*found*/ found, /*touch*/ touch, /*voxel_pixels*/ o.voxel_pixels, /*budget*/ o.budget })
{
	setAutomaticCulling(scene::EAC_OFF);
}

void View::update(ClientMap &map, v3s16 offset, v3f camera, float range, const std::vector<Body> &bodies, float dtime)
{
	TF_ZONE("Plants update");
	m_frame.map = &map;
	m_frame.offset = offset;
	m_frame.camera = camera;
	m_frame.range = range;
	catalogue.step(dtime);
	m_frame.since_scan += dtime;
	if (found.scanning() || m_frame.since_scan >= SCAN_EVERY) {
		if (!found.scanning())
			m_frame.since_scan = 0;
		found.scan(map, camera, range, draw.wholeMost()); // (a share a frame)
	}
	found.step(map, camera, draw.wholeMost());
	touch.step(found.all(), map, offset, bodies, dtime);
}

void View::OnRegisterSceneNode()
{
	if (IsVisible)
		SceneManager->registerNodeForRendering(this, scene::ESNRP_SOLID);
	ISceneNode::OnRegisterSceneNode();
}

void View::render()
{
	if (m_frame.map)
		draw.render(SceneManager, *m_frame.map, m_frame.offset, m_frame.camera, m_frame.range);
}

} // namespace plants
