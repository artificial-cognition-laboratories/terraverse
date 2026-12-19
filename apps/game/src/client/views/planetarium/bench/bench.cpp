// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/planetarium/bench/bench.h"
#include "src/engine/platform/base/constants.h"
#include <IEventReceiver.h>
#include <algorithm>
#include <cmath>

namespace planetarium {

namespace {

// how far round the ground looked at its shadows are cast, in how far the camera's looking from (leaning, the land
// seen goes on to the horizon: its shadows only near, where they're read)
constexpr double REACH = 2.5, REACH_LEAST = 64;

// the way to a sun at a bearing (clockwise from north) and height over the horizon, over the ground at `up`
OrbitCamera::Vec sunOver(const OrbitCamera::Vec &up, double azimuth, double elevation);

} // namespace

bool Bench::mouse(const SEvent &event, OrbitCamera &camera)
{
	if (!m_look.on || event.EventType != EET_MOUSE_INPUT_EVENT)
		return false;
	const SEvent::SMouseInput &m = event.MouseInput;
	switch (m.Event) {
	case EMIE_RMOUSE_PRESSED_DOWN:
		m_leaning = true;
		m_x = m.X;
		m_y = m.Y;
		return true;
	case EMIE_RMOUSE_LEFT_UP:
		m_leaning = false;
		return true;
	case EMIE_MOUSE_MOVED:
		if (!m_leaning)
			return false;
		camera.lean(m.X - m_x, m.Y - m_y);
		m_x = m.X;
		m_y = m.Y;
		return true;
	default:
		return false;
	}
}

void Bench::update(OrbitCamera &camera, const std::shared_ptr<const terragen::World> &world, double dt)
{
	if (!m_look.on) {
		camera.tilted(0);
		camera.ground(0);
		return;
	}
	// (a camera leaning already keeps its own: a body made again keeps the view, Planetarium::keep)
	if (camera.asked() == 0)
		camera.tilted(m_look.tilt);
	// (the land drawn taller stands taller under it)
	camera.ground(m_underfoot.at(world, camera.up(), camera.altitude(), dt) * m_look.lift);
}

Lit::Bench Bench::light(const Frame &f)
{
	if (!m_look.on)
		return {};
	Lit::Bench out;
	out.on = true;
	out.relief = (float)m_look.relief;
	out.lift = (float)((m_look.lift - 1) * BS);
	out.mode = (int)m_look.colour;
	out.ramp = (float)m_look.ramp;
	out.tall = (float)m_look.lift;
	const OrbitCamera::Vec sun = sunOver(f.camera.up(), m_look.azimuth, m_look.elevation);
	out.sun = v3f((f32)sun.x, (f32)sun.y, (f32)sun.z);
	if (m_look.shadows) {
		if (!m_shadows)
			m_shadows = std::make_unique<Shadows>(Shadows::Opts{ .driver = f.driver, .shaders = f.shaders });
		const OrbitCamera::Vec &u = f.camera.up();
		const double ground = f.camera.sea() + f.camera.groundLevel();
		const Shadows::Map map = m_shadows->draw({ .tiles = f.tiles, .eye = f.eye,
			.target = { u.x * ground, u.y * ground, u.z * ground }, .sun = sun,
			.reach = std::max(REACH_LEAST, f.camera.altitude() * REACH), .lift = out.lift });
		out.shadows = map.texture;
		out.toShadows = map.toShadows;
		out.bias = map.bias;
	}
	return out;
}

void Bench::holes(video::IVideoDriver *driver, const video::SMaterial &land, double sea, const v3f &centre)
{
	if (m_look.on && m_look.holes)
		m_core.draw(driver, land, sea, centre);
}

namespace {

OrbitCamera::Vec sunOver(const OrbitCamera::Vec &up, double azimuth, double elevation)
{
	// north along the ground there (at a pole, any way), east across it (as planet_lit_shader has them)
	OrbitCamera::Vec n{ -up.x * up.y, 1 - up.y * up.y, -up.z * up.y };
	double l = std::hypot(n.x, n.y, n.z);
	if (l < 1e-6)
		n = { 1, 0, 0 }, l = 1;
	n = { n.x / l, n.y / l, n.z / l };
	const OrbitCamera::Vec e{ up.y * n.z - up.z * n.y, up.z * n.x - up.x * n.z, up.x * n.y - up.y * n.x };
	const double ca = std::cos(azimuth), sa = std::sin(azimuth), ce = std::cos(elevation), se = std::sin(elevation);
	return { (n.x * ca + e.x * sa) * ce + up.x * se, (n.y * ca + e.y * sa) * ce + up.y * se,
		(n.z * ca + e.z * sa) * ce + up.z * se };
}

} // namespace

} // namespace planetarium
