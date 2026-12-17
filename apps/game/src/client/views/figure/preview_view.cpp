// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/figure/preview_view.h"
#include "src/client/views/figure/figure_mesh.h"
#include "src/client/views/planetarium/camera.h"
#include "src/shared/platform/system/porting.h"
#include "library/universe/entities/figure/catalogue.h"
#include <IVideoDriver.h>
#include <SMaterial.h>
#include <algorithm>
#include <cmath>

namespace {

constexpr float FOV = 0.5f;      // radians, up and down
constexpr float MIDDLE = 0.95f;  // nodes up from its feet: what the camera looks at
constexpr float TALLEST = 2.6f;  // nodes of it kept in view (a jump's height and a margin)
constexpr float LINES = 0.5f;    // nodes between the floor's lines
constexpr float FLOOR = 3.f;     // nodes of floor each way
constexpr u8 GHOST = 70;         // the ghost's alpha
constexpr float LEG = (figure::THIGH + figure::SHIN) * figure::FIGURE_SCALE; // nodes a recorded leg's made
const video::SColor GROUND(255, 7, 11, 17);  // theme.css: --night-0
const video::SColor LINE(255, 34, 44, 58);
const video::SColor BONE(255, 132, 169, 210); // --dt-action: the accent, quieted

} // namespace

PreviewView::PreviewView(Opts o) :
	m_library(o.library)
{}

PreviewView::~PreviewView() = default;

void PreviewView::hide()
{
	m_shown = false;
	m_last = 0;
}

void PreviewView::play(const std::string &role, const std::string &variant, const std::optional<std::string> &ghost)
{
	// (built first: a variant it hasn't throws with nothing changed; then the old preview goes before its library)
	auto library = std::make_unique<figure::Library>(m_library.current()->choosing(role, variant));
	m_main.reset();
	m_main_library = std::move(library);
	m_main.emplace(*m_main_library);
	m_role = role;
	m_main->show(role);
	m_main->pace(m_pace);
	m_along = 0;
	m_ghost.reset();
	m_ghost_library.reset();
	if (ghost) {
		m_ghost_library = std::make_unique<figure::Library>(m_library.current()->choosing(role, *ghost));
		m_ghost.emplace(*m_ghost_library);
		m_ghost->show(role);
		m_ghost->pace(m_pace);
	}
}

void PreviewView::pace(float legs)
{
	m_pace = legs;
	if (m_main)
		m_main->pace(legs);
	if (m_ghost)
		m_ghost->pace(legs);
}

void PreviewView::speed(float times)
{
	m_speed = std::clamp(times, 0.05f, 2.f);
}

void PreviewView::hold(bool held)
{
	m_held = held;
}

void PreviewView::draw(video::IVideoDriver *driver)
{
	if (!m_shown || m_rect.getArea() <= 0 || !m_main)
		return;
	const u64 now = porting::getTimeMs();
	const float real = m_last ? std::clamp((now - m_last) / 1000.f, 0.001f, 0.1f) : 1 / 60.f;
	m_last = now;
	const float dt = m_held ? 0.f : real * m_speed;
	const figure::Bones bones = m_main->step(std::max(dt, 1e-4f)); // (held: posed again where it is)
	const std::optional<figure::Bones> ghost = m_ghost ? std::optional(m_ghost->step(std::max(dt, 1e-4f))) : std::nullopt;
	// the floor goes by at a stride's pace: how fast it's going, as well as how
	const std::shared_ptr<const figure::Catalogue> c = m_main_library->current();
	if (c->cycles().count(m_role)) {
		const figure::Cycle &cycle = c->cycle(m_role);
		m_along += (m_pace >= 0 ? m_pace : cycle.pace) * LEG * dt;
	}
	const float yaw = m_orbit.yaw, pitch = std::clamp(m_orbit.pitch, -1.4f, 1.4f);

	const core::dimension2du window = driver->getScreenSize();
	driver->draw2DRectangle(GROUND, m_rect);
	driver->setViewPort(m_rect);
	driver->clearBuffers(video::ECBF_DEPTH);
	const float aspect = (float)m_rect.getWidth() / std::max(1, m_rect.getHeight());
	const float distance = (TALLEST / 2) / std::tan(FOV / 2) * std::max(1.f, 0.7f / aspect) * std::clamp(m_orbit.zoom, 0.2f, 4.f);
	const v3f target(0, MIDDLE, 0);
	const v3f eye = target + v3f(std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)) * distance;
	core::matrix4 view;
	view.buildCameraLookAtMatrixLH(eye, target, v3f(0, 1, 0));
	driver->setTransform(video::ETS_PROJECTION, planetarium::OrbitCamera::perspective(aspect, 0.1f, 50.f, FOV));
	driver->setTransform(video::ETS_VIEW, view);
	driver->setTransform(video::ETS_WORLD, core::IdentityMatrix);
	floor(driver, m_along);
	const bool body = (int)m_shows & (int)Shows::BODY, bare = (int)m_shows & (int)Shows::SKELETON;
	if (body)
		figure_mesh::draw(driver, figure_mesh::build(bones, core::IdentityMatrix));
	if (ghost)
		figure_mesh::ghost(driver, figure_mesh::build(*ghost, core::IdentityMatrix), GHOST);
	if (bare)
		skeleton(driver, bones);
	driver->setViewPort(core::recti(0, 0, window.Width, window.Height));
}

// Lines across the floor, going back under its feet as far as it's gone; one along, where it goes.
void PreviewView::floor(video::IVideoDriver *driver, float along)
{
	video::SMaterial mat;
	mat.FogEnable = false;
	driver->setMaterial(mat);
	const float offset = std::fmod(along, LINES);
	for (float z = -FLOOR - offset; z <= FLOOR; z += LINES)
		driver->draw3DLine(v3f(-FLOOR / 2, 0, z), v3f(FLOOR / 2, 0, z), LINE);
	driver->draw3DLine(v3f(0, 0, -FLOOR), v3f(0, 0, FLOOR), LINE);
}

// Each bone as a line down its length, over everything: how it's moving, with nothing in the way.
void PreviewView::skeleton(video::IVideoDriver *driver, const figure::Bones &bones)
{
	video::SMaterial mat;
	mat.FogEnable = false;
	mat.ZBuffer = video::ECFN_DISABLED;
	mat.Thickness = 2;
	driver->setMaterial(mat);
	figure::eachBoneBox(bones, [&](const core::matrix4 &m, v3f size, v3f centre, figure::BoneColour) {
		// along its longest side
		v3f half(0);
		if (size.Y >= size.X && size.Y >= size.Z)
			half.Y = size.Y / 2;
		else if (size.X >= size.Z)
			half.X = size.X / 2;
		else
			half.Z = size.Z / 2;
		v3f a = centre - half, b = centre + half;
		m.transformVect(a);
		m.transformVect(b);
		driver->draw3DLine(a, b, BONE);
	});
}
