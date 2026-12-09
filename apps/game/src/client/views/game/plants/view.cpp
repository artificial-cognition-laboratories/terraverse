// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/view.h"
#include "library/trace/trace.h"
#include "src/shared/util/math/numeric.h"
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
	found({ /*ndef*/ o.ndef, /*budget*/ o.budget }),
	touch({ /*catalogue*/ catalogue, /*driver*/ o.smgr->getVideoDriver() }),
	draw({ /*catalogue*/ catalogue, /*found*/ found, /*touch*/ touch, /*voxel_pixels*/ o.voxel_pixels, /*budget*/ o.budget }),
	riding({ /*catalogue*/ catalogue, /*ndef*/ o.ndef }),
	m_budget(o.budget)
{
	setAutomaticCulling(scene::EAC_OFF);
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
	if (m_frame.map)
		draw.render(SceneManager, *m_frame.map, m_frame.offset, m_frame.camera, m_frame.range);
	riding.render(SceneManager->getVideoDriver());
}

} // namespace plants
