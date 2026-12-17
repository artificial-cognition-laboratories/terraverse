// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/effects/stage.h"
#include <IVideoDriver.h>
#include <algorithm>
#include <cmath>

namespace lab::effects_lab {

namespace {

constexpr int FLOOR = 12;  // nodes out from the middle the floor reaches
constexpr int WALL_X = 5;  // the wall: a row of blocks this far along x, WALL_HIGH high
constexpr int WALL_HIGH = 2;
constexpr float FIT = 16;  // m the camera stands back
constexpr float FOV = 0.8f;
const v3f TARGET(0, 1, 0);

struct Look
{
	video::SColor sky, tile_a, tile_b, wall;
};
// Each scene's colours, by Scene
constexpr Look LOOKS[] = {
	{ { 255, 7, 11, 17 }, { 255, 30, 34, 38 }, { 255, 25, 29, 33 }, { 255, 44, 46, 52 } },  // theme.css --night-0
	{ { 255, 120, 160, 205 }, { 255, 98, 140, 70 }, { 255, 88, 128, 62 }, { 255, 128, 122, 112 } },
};

bool wall(int x, int y, int z)
{
	return x == WALL_X && y >= 0 && y < WALL_HIGH && std::abs(z) <= 3;
}
// A block's top and the sides that show, as Quads
void block(std::vector<shell::Quads::Quad> &out, int x, int y, int z, video::SColor colour);

} // namespace

Stage::Stage() :
	m_solid([](int x, int y, int z) { return y < 0 || wall(x, y, z); }),
	m_orbit({ .yaw = 0.7f, .pitch = 0.45f, .lowest = 0.05f, .fov = FOV })
{
	lay();
}

void Stage::scene(Scene s)
{
	if (s == m_scene)
		return;
	m_scene = s;
	lay();
}

void Stage::draw(video::IVideoDriver *driver, const effects::Effects &fx)
{
	if (m_rect.getArea() <= 0)
		return;
	if (!m_draw) {
		m_shaders.reset(createShaderSource());
		m_draw = std::make_unique<EffectsDraw>(EffectsDraw::Opts{ .driver = driver, .shaders = m_shaders.get(), .scale = 1 });
	}
	const core::dimension2du window = driver->getScreenSize();
	driver->draw2DRectangle(LOOKS[(size_t)m_scene].sky, m_rect);
	driver->setViewPort(m_rect);
	driver->clearBuffers(video::ECBF_DEPTH);
	m_orbit.look(driver, TARGET, FIT, (float)m_rect.getWidth() / std::max(1, m_rect.getHeight()));
	m_floor.draw(driver);
	m_draw->draw(fx, v3f(0, 0, 0));
	driver->setViewPort(core::recti(0, 0, window.Width, window.Height));
}

bool Stage::handle(const SEvent &event)
{
	if (!m_orbit.handle(event, m_rect))
		return false;
	if (const std::optional<v2s32> click = m_orbit.clicked()) {
		const Orbit::Ray ray = m_orbit.ray(*click, m_rect, TARGET, FIT);
		if (ray.way.Y < -1e-3f) {
			const v3f at = ray.from + ray.way * (-ray.from.Y / ray.way.Y);
			if (std::abs(at.X) <= FLOOR && std::abs(at.Z) <= FLOOR)
				m_clicked = at;
		}
	}
	return true;
}

void Stage::lay()
{
	const Look &look = LOOKS[(size_t)m_scene];
	shell::Quads::Mesh mesh;
	mesh.version = ++m_version;
	for (int x = -FLOOR; x < FLOOR; x++)
		for (int z = -FLOOR; z < FLOOR; z++)
			block(mesh.quads, x, -1, z, (x + z) % 2 ? look.tile_a : look.tile_b);
	for (int y = 0; y < WALL_HIGH; y++)
		for (int z = -3; z <= 3; z++)
			block(mesh.quads, WALL_X, y, z, look.wall);
	m_floor.set(std::move(mesh));
}

namespace {

void block(std::vector<shell::Quads::Quad> &out, int x, int y, int z, video::SColor colour)
{
	const v3f o((float)x, (float)y, (float)z);
	const auto quad = [&](v3f a, v3f b, v3f c, v3f d, v3f normal) {
		shell::Quads::Quad q;
		q.corner[0] = o + a;
		q.corner[1] = o + b;
		q.corner[2] = o + c;
		q.corner[3] = o + d;
		q.normal = normal;
		std::fill(std::begin(q.colour), std::end(q.colour), colour);
		out.push_back(q);
	};
	quad({ 0, 1, 0 }, { 0, 1, 1 }, { 1, 1, 1 }, { 1, 1, 0 }, { 0, 1, 0 });
	if (y >= 0) { // (the floor shows only its top)
		quad({ 0, 0, 0 }, { 0, 1, 0 }, { 1, 1, 0 }, { 1, 0, 0 }, { 0, 0, -1 });
		quad({ 1, 0, 1 }, { 1, 1, 1 }, { 0, 1, 1 }, { 0, 0, 1 }, { 0, 0, 1 });
		quad({ 0, 0, 1 }, { 0, 1, 1 }, { 0, 1, 0 }, { 0, 0, 0 }, { -1, 0, 0 });
		quad({ 1, 0, 0 }, { 1, 1, 0 }, { 1, 1, 1 }, { 1, 0, 1 }, { 1, 0, 0 });
	}
}

} // namespace

} // namespace lab::effects_lab
