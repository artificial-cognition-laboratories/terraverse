// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/floragen/view.h"
#include "src/client/app/shell/lab/common/figure.h"
#include <IVideoDriver.h>
#include <SMaterial.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace lab::floragen {

namespace {

constexpr float FOV = 0.7f;
const video::SColor NIGHT(255, 7, 11, 17); // theme.css --night-0, as the wiki's scenes
const video::SColor CAP(255, 110, 160, 200), OVER(255, 230, 80, 70);
const float FIGURE_STEP = 0.8f;  // how far off the plant's side the figure stands

void boxLines(std::vector<video::S3DVertex> &out, v3f lo, v3f hi, video::SColor colour);

} // namespace

View::View(Opts opts) :
	m_opts(opts),
	m_orbit({ /* yaw */ 0.7f, /* pitch */ 0.35f, /* lowest */ -0.2f, /* fov */ FOV })
{
	scenery();
}

View::~View()
{
	if (m_texture)
		m_driver->removeTexture(m_texture);
}

void View::show(std::shared_ptr<const Plant> plant)
{
	if (!plant || plant == m_plant)
		return;
	const bool resized = !m_plant || m_plant->box.getExtent() != plant->box.getExtent() || m_plant->low != plant->low ||
			m_plant->high != plant->high || m_plant->land.quads.size() != plant->land.quads.size();
	m_plant = std::move(plant);
	m_quads.set(m_plant->mesh);
	m_land.set(m_plant->land);
	m_stale = true;
	if (resized)
		frame();
}

bool View::over() const
{
	if (!m_cap || !m_plant || m_plant->mesh.quads.empty())
		return false;
	const aabb3f &b = m_plant->box;
	const float half = std::max({ -b.MinEdge.X, b.MaxEdge.X, -b.MinEdge.Z, b.MaxEdge.Z });
	return b.MaxEdge.Y > m_cap->tall + 0.01f || half > m_cap->half + 0.01f;
}

void View::draw(video::IVideoDriver *driver)
{
	if (m_rect.getArea() <= 0)
		return;
	const core::dimension2du window = driver->getScreenSize();
	const core::dimension2du size(m_rect.getWidth(), m_rect.getHeight());
	if (m_opts.camera == Camera::Turned) {
		driver->draw2DRectangle(NIGHT, m_rect);
		driver->setViewPort(m_rect);
		driver->clearBuffers(video::ECBF_DEPTH);
		render(driver, size);
		driver->setViewPort(core::recti(0, 0, window.Width, window.Height));
		return;
	}
	if (m_texture && m_texture->getSize() != size) {
		driver->removeTexture(m_texture);
		m_texture = nullptr;
	}
	if (!m_texture) {
		m_driver = driver;
		m_texture = driver->addRenderTargetTexture(size, "floragen lab view", video::ECF_A8R8G8B8);
		if (!m_texture)
			throw std::runtime_error("floragen lab: the driver made no texture to draw a plant into");
		m_stale = true;
	}
	if (m_stale) {
		driver->setRenderTarget(m_texture, video::ECBF_COLOR | video::ECBF_DEPTH, NIGHT);
		driver->setViewPort(core::recti(0, 0, size.Width, size.Height));
		render(driver, size);
		driver->setRenderTarget(nullptr, 0);
		driver->setViewPort(core::recti(0, 0, window.Width, window.Height));
		m_stale = false;
	}
	driver->draw2DImage(m_texture, m_rect.UpperLeftCorner);
}

void View::render(video::IVideoDriver *driver, core::dimension2du size)
{
	const float aspect = (float)size.Width / std::max(1u, size.Height);
	m_orbit.look(driver, m_target, m_fit, aspect);
	m_land.draw(driver);
	m_quads.draw(driver);
	m_figure.draw(driver);
	// the cap's box: red when it's grown past
	std::vector<video::S3DVertex> lines;
	if (m_cap)
		boxLines(lines, v3f(-m_cap->half, 0, -m_cap->half), v3f(m_cap->half, m_cap->tall, m_cap->half), over() ? OVER : CAP);
	std::vector<u16> ix(lines.size());
	for (size_t i = 0; i < ix.size(); i++)
		ix[i] = (u16)i;
	video::SMaterial mat;
	mat.MaterialType = video::EMT_SOLID;
	mat.FogEnable = false;
	mat.ColorMask = video::ECP_RGB;
	driver->setMaterial(mat);
	if (!lines.empty())
		driver->drawVertexPrimitiveList(lines.data(), (u32)lines.size(), ix.data(), (u32)ix.size() / 2, video::EVT_STANDARD, scene::EPT_LINES, video::EIT_16BIT);
}

bool View::handle(const SEvent &event)
{
	return m_opts.camera == Camera::Turned && m_orbit.handle(event, m_rect);
}

// Framed to the plant, the figure beside it and the ground they stand on: looking at the middle of it all, far enough
// back for all of it
void View::frame()
{
	const aabb3f &b = m_plant->box;
	const float top = std::max({ b.MaxEdge.Y, figure::TALL + std::max(0.f, m_plant->high) });
	const float bottom = std::min(0.f, m_plant->low);
	const float wide = std::max({ -b.MinEdge.X, b.MaxEdge.X, -b.MinEdge.Z, b.MaxEdge.Z, 0.5f });
	const float left = -wide, right = wide + FIGURE_STEP + figure::HALF;
	m_target = v3f((left + right) / 2, bottom + (top - bottom) * 0.45f, 0);
	m_fit = std::max(top - bottom, right - left) * 0.5f / std::tan(FOV / 2) * 1.2f + wide * 0.5f;
	scenery();
}

// What's always there besides its ground (the plant's own: Plant::land): the figure beside it, standing on the ground
void View::scenery()
{
	const aabb3f box = m_plant ? m_plant->box : aabb3f(v3f(0), v3f(0));
	const float wide = std::max({ -box.MinEdge.X, box.MaxEdge.X, -box.MinEdge.Z, box.MaxEdge.Z, 0.5f });
	// a figure for scale, standing a step off the plant's side: legs, body, head (none beside nothing: a plant that
	// can't live there)
	shell::Quads::Mesh scale;
	scale.version = (u64)(wide * 1000) + 1;
	if (m_plant && m_plant->mesh.quads.empty()) {
		scale.version = 0;
		m_figure.set(std::move(scale));
		return;
	}
	const float x = wide + FIGURE_STEP;
	const float y = m_plant ? m_plant->ground.at((int32_t)std::lround(x), 0) / 16.f : 0;
	scale.version = scale.version * 131 + (u64)(y * 16 + 1000);
	figure::person(scale.quads, v3f(x, y, 0));
	m_figure.set(std::move(scale));
}

namespace {

void boxLines(std::vector<video::S3DVertex> &out, v3f lo, v3f hi, video::SColor colour)
{
	const v3f c[8] = { { lo.X, lo.Y, lo.Z }, { hi.X, lo.Y, lo.Z }, { hi.X, hi.Y, lo.Z }, { lo.X, hi.Y, lo.Z },
		{ lo.X, lo.Y, hi.Z }, { hi.X, lo.Y, hi.Z }, { hi.X, hi.Y, hi.Z }, { lo.X, hi.Y, hi.Z } };
	const int edges[12][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 }, { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
	for (const auto &e : edges) {
		out.push_back({ c[e[0]], v3f(), colour, v2f() });
		out.push_back({ c[e[1]], v3f(), colour, v2f() });
	}
}

} // namespace

} // namespace lab::floragen
