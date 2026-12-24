// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/planetarium/space/plane_sky.h"
#include "src/client/views/planetarium/space/sphere.h"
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

constexpr double SUN_FAR = 1e9;               // blocks: how far the eye takes the sun to be (only its angle counts)

v3f sunWay(float time);
core::matrix4 heavens(float time);
}

PlaneSky::PlaneSky(scene::ISceneManager *smgr, IShaderSource *ssrc) :
	scene::ISceneNode(smgr->getRootSceneNode(), smgr, -1),
	m_system(std::make_unique<const terragen::System>(terragen::SystemSpec::forWorld(terragen::WorldCode::decode(NOMINAL).system()))),
	m_galaxy(ssrc),
	m_sphere(unitSphere()),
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
	m_heavens = heavens(time);
	m_fov = camera.getFovY();
	m_aspect = node->getAspectRatio();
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
	{
		// the stars first, the air over them: by day it hides them, at night they show through
		TF_ZONE("Plane sky: galaxy");
		const v3f sun = m_light ? m_light->way : v3f(0, 1, 0);
		const Eye::Vec at{ sun.X * SUN_FAR, sun.Y * SUN_FAR, sun.Z * SUN_FAR };
		// the sun dazzles only while it's up: below the horizon the ground's between
		std::vector<Eye::Thing> things;
		if (sun.Y > 0)
			things.push_back({ at, SUN_FAR * std::sqrt(1 - SUN_COS * SUN_COS), true });
		core::matrix4 turned = view; // at infinity: turned, not moved
		turned.setTranslation(v3f(0, 0, 0));
		const float open = m_eye.look({ turned, m_fov, m_aspect, things, at });
		driver->setTransform(video::ETS_VIEW, turned * m_heavens);
		const u32 height = driver->getCurrentRenderTargetSize().Height;
		m_galaxy.draw(driver, { m_aspect, m_fov, height, 1, open, 0, m_sphere.get() });
	}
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

// The stars' frame at `time`, in the scene's axes: the galaxy's y on the pole (north, LATITUDE up), its x and z
// turning about it with the sun, one turn a day (no year: the same stars every night)
core::matrix4 heavens(float time)
{
	const double h = 2 * M_PI * (time - 0.5);
	const v3f east(1, 0, 0), pole(0, (f32)std::sin(LATITUDE), (f32)std::cos(LATITUDE));
	const v3f noon(0, (f32)std::cos(LATITUDE), (f32)-std::sin(LATITUDE)); // the equator's highest point
	const v3f x = east * (f32)-std::sin(h) + noon * (f32)std::cos(h); // where the sun's way is (sunWay)
	const v3f z = east * (f32)std::cos(h) + noon * (f32)std::sin(h);  // a quarter turn on, so it's a turn, not a mirror
	core::matrix4 m;
	m[0] = x.X, m[1] = x.Y, m[2] = x.Z;
	m[4] = pole.X, m[5] = pole.Y, m[6] = pole.Z;
	m[8] = z.X, m[9] = z.Y, m[10] = z.Z;
	return m;
}

} // namespace

} // namespace planetarium
