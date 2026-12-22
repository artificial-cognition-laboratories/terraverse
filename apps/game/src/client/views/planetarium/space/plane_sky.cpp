// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/planetarium/space/plane_sky.h"
#include "library/platform/trace/trace.h"
#include "library/universe/space/system/system.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "src/client/render/gputime/gputime.h"
#include "src/client/views/game/camera.h"
#include "src/client/views/game/sky/solar.h"
#include <ICameraSceneNode.h>
#include <ISceneManager.h>
#include <IVideoDriver.h>
#include <algorithm>
#include <cmath>

namespace planetarium {

namespace {
constexpr double LATITUDE = 40 * M_PI / 180; // north: noon's sun stands south, 50° up
constexpr float SUN_COS = 0.99999f;           // its disc, about a quarter degree across, as ours
// whose star and air a plane has: the default world's (its seed "terra"), a sun and sky like ours
constexpr const char *NOMINAL = "TF30.dGVycmE";

v3f sunWay(float time);
}

PlaneSky::PlaneSky(scene::ISceneManager *smgr, IShaderSource *ssrc) :
	scene::ISceneNode(smgr->getRootSceneNode(), smgr, -1),
	m_system(std::make_unique<const terragen::System>(terragen::SystemSpec::forWorld(terragen::WorldCode::decode(NOMINAL).system()))),
	m_air(ssrc, *m_system, m_system->playable())
{
	setAutomaticCulling(scene::EAC_OFF); // all round the camera
}

PlaneSky::~PlaneSky() = default;

void PlaneSky::update(const Camera &camera, float time)
{
	TF_ZONE("Plane sky");
	const v3f way = sunWay(time);
	m_air.update(0, 0, Air::Star{ way, 1, SUN_COS }, std::nullopt);
	const air::Rgb &tint = m_air.tint();
	solar::tint({ (float)tint[0], (float)tint[1], (float)tint[2] });

	// the sight, in the scene's own axes: a plane's up is the scene's (the camera's up need not be square to its look)
	scene::ICameraSceneNode *node = camera.getCameraNode();
	const v3f ahead = (node->getTarget() - node->getAbsolutePosition()).normalize();
	const v3f right = node->getUpVector().crossProduct(ahead).normalize();
	if (right.getLengthSQ() > 0.5f)
		m_sight = Air::View{ ahead, right, ahead.crossProduct(right).normalize(), (f32)std::tan(camera.getFovY() / 2),
				node->getAspectRatio() };

	// as a planet's sky lights it (Sky::update): the sun eased in over its first few degrees
	const double rising = std::clamp(way.Y / 0.1, 0.0, 1.0);
	const double risen = rising * rising * (3 - 2 * rising);
	m_light = Sky::Light{ way, (f32)risen };
	const double sun = risen * m_air.through() * m_air.brightness();
	const air::Rgb sky = m_air.skyLight();
	m_daylight = Daylight{ way, video::SColorf((f32)(tint[0] * sun), (f32)(tint[1] * sun), (f32)(tint[2] * sun)),
			video::SColorf((f32)sky[0], (f32)sky[1], (f32)sky[2]), {} };
	const std::array<air::Rgb, 9> dome = m_air.dome();
	for (int k = 0; k < 9; k++)
		m_daylight->dome[k] = video::SColorf((f32)dome[k][0], (f32)dome[k][1], (f32)dome[k][2]);
}

void PlaneSky::OnRegisterSceneNode()
{
	if (IsVisible && m_sight)
		SceneManager->registerNodeForRendering(this, scene::ESNRP_SKY_BOX);
	ISceneNode::OnRegisterSceneNode();
}

void PlaneSky::render()
{
	TF_ZONE("Plane sky render");
	gpu::Zone gpu("Plane sky");
	if (!m_sight || SceneManager->getSceneNodeRenderPass() != scene::ESNRP_SKY_BOX)
		return;
	video::IVideoDriver *driver = SceneManager->getVideoDriver();
	const core::matrix4 projection = driver->getTransform(video::ETS_PROJECTION);
	const core::matrix4 view = driver->getTransform(video::ETS_VIEW);
	m_air.draw(driver, *m_sight);
	// what follows draws in the camera's own depth
	driver->clearBuffers(video::ECBF_DEPTH);
	driver->setTransform(video::ETS_PROJECTION, projection);
	driver->setTransform(video::ETS_VIEW, view);
}

namespace {

// The sun's way at `time` (0 to 1 of the day), in the scene's axes: x east, y up, z north. Its hour angle from
// noon, on the equinox (no seasons on a plane), seen from LATITUDE.
v3f sunWay(float time)
{
	const double h = 2 * M_PI * (time - 0.5);
	return v3f((f32)-std::sin(h), (f32)(std::cos(LATITUDE) * std::cos(h)), (f32)(-std::sin(LATITUDE) * std::cos(h))).normalize();
}

} // namespace

} // namespace planetarium
