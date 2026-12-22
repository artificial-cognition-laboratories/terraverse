// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/herbgen/meadow.h"
#include "src/client/app/shell/lab/common/figure.h"
#include <IVideoDriver.h>
#include <IImage.h>
#include <SMaterial.h>
#include <algorithm>
#include <cmath>

namespace lab::herbgen {

namespace {

constexpr float FOV = 0.7f, QUARTER = 0.25f;
const video::SColor SKY(255, 118, 146, 176);
const float FIELD = 3; // a field's and a row's length, blocks

// The turf under it all, x and z from -half to half: its top in quarters, each a shade off the next, its sides earth
shell::Quads::Mesh turf(float half, u64 version);

} // namespace

Meadow::Meadow() :
	m_orbit({ .yaw = 0.6f, .pitch = 0.45f, .lowest = -0.1f, .fov = FOV })
{}

Meadow::~Meadow()
{
	for (video::ITexture *t : m_textures)
		m_driver->removeTexture(t);
}

void Meadow::show(Show s)
{
	const bool laid = s.layout != m_show.layout || s.herb.width != m_show.herb.width || s.stages.size() != m_show.stages.size() ||
			s.stage != m_show.stage || s.herb.height != m_show.herb.height;
	m_show = std::move(s);
	m_stale = true;
	if (laid || m_standing.empty())
		lay();
}

void Meadow::draw(video::IVideoDriver *driver)
{
	if (m_rect.getArea() <= 0 || m_show.sprites.empty())
		return;
	if (m_stale)
		textures(driver);
	const core::dimension2du window = driver->getScreenSize();
	driver->draw2DRectangle(SKY, m_rect);
	driver->setViewPort(m_rect);
	driver->clearBuffers(video::ECBF_DEPTH);
	m_orbit.look(driver, m_target, m_fit, (float)m_rect.getWidth() / std::max(1, m_rect.getHeight()));
	m_land.draw(driver);
	m_figure.draw(driver);
	// each stage's sprites in one go: two crossed quads each, as the game's spots (spots::of)
	const float size = m_show.herb.width * QUARTER, half = size * 0.7071f;
	for (size_t st = 0; st < m_textures.size(); st++) {
		std::vector<video::S3DVertex> v;
		std::vector<u16> ix;
		const float tall = m_show.stages[st].height * QUARTER;
		for (const Standing &s : m_standing) {
			if (s.stage != (int)st)
				continue;
			for (const float a : { s.turn + 0.7854f, s.turn - 0.7854f }) {
				const v3f across(std::cos(a) * half, 0, std::sin(a) * half);
				const u16 base = (u16)v.size();
				const video::SColor white(255, 255, 255, 255);
				v.emplace_back(s.foot - across, v3f(0, 0, 1), white, v2f(0, 1));
				v.emplace_back(s.foot + across, v3f(0, 0, 1), white, v2f(1, 1));
				v.emplace_back(s.foot + across + v3f(0, tall, 0), v3f(0, 0, 1), white, v2f(1, 0));
				v.emplace_back(s.foot - across + v3f(0, tall, 0), v3f(0, 0, 1), white, v2f(0, 0));
				for (const u16 i : { 0, 1, 2, 0, 2, 3 })
					ix.push_back(base + i);
			}
		}
		if (v.empty())
			continue;
		video::SMaterial mat;
		mat.MaterialType = video::EMT_TRANSPARENT_ALPHA_CHANNEL_REF;
		mat.MaterialTypeParam = 0.5f;
		mat.BackfaceCulling = false;
		mat.FogEnable = false;
		mat.setTexture(0, m_textures[st]);
		mat.forEachTexture([](video::SMaterialLayer &tex) {
			tex.MinFilter = video::ETMINF_NEAREST_MIPMAP_NEAREST;
			tex.MagFilter = video::ETMAGF_NEAREST;
		});
		driver->setMaterial(mat);
		driver->drawVertexPrimitiveList(v.data(), (u32)v.size(), ix.data(), (u32)ix.size() / 3, video::EVT_STANDARD,
				scene::EPT_TRIANGLES, video::EIT_16BIT);
	}
	driver->setViewPort(core::recti(0, 0, window.Width, window.Height));
}

bool Meadow::handle(const SEvent &event)
{
	return m_orbit.handle(event, m_rect);
}

// Where each sprite stands, the turf under them, the figure beside, and the camera framed on it all
void Meadow::lay()
{
	m_standing.clear();
	const float cell = m_show.herb.width * QUARTER;
	const int across = std::max(1, (int)std::lround(FIELD / cell));
	const auto turnOf = [](int i, int j) { return ((i * 7 + j * 13) % 4) * 1.5708f; }; // (as a spot's: a quarter turn by where it is)
	float extent = cell;
	switch (m_show.layout) {
	case Layout::Single:
		m_standing.push_back({ m_show.stage, v3f(0), 0 });
		break;
	case Layout::Field:
		for (int i = 0; i < across; i++)
			for (int j = 0; j < across; j++)
				m_standing.push_back({ m_show.stage, v3f((i + 0.5f) * cell - FIELD / 2, 0, (j + 0.5f) * cell - FIELD / 2), turnOf(i, j) });
		extent = FIELD;
		break;
	case Layout::Rows: { // a row of each stage, the youngest at the front
		const int rows = (int)m_show.stages.size();
		for (int r = 0; r < rows; r++)
			for (int i = 0; i < across; i++)
				m_standing.push_back({ r, v3f((i + 0.5f) * cell - FIELD / 2, 0, (rows / 2.f - r - 0.5f) * cell * 1.5f), turnOf(i, r) });
		extent = std::max(FIELD, rows * cell * 1.5f);
		break;
	}
	}
	const float half = std::ceil(extent / 2 + 0.5f);
	m_land.set(turf(half, ++m_version));
	// the figure behind and to the side, so it's never in front of what's shown; the camera on the plants
	shell::Quads::Mesh scale;
	scale.version = m_version;
	figure::person(scale.quads, v3f(extent / 2 + 0.6f, 0, -extent / 2 - 0.6f));
	m_figure.set(std::move(scale));
	const float tall = m_show.herb.height * QUARTER;
	if (m_show.layout == Layout::Single) {
		m_target = v3f(0, tall * 0.5f, 0);
		m_fit = std::max(tall, 0.6f) * 0.5f / std::tan(FOV / 2) * 1.8f;
	} else {
		m_target = v3f(0, tall * 0.3f, 0);
		m_fit = (extent + 0.8f) * 0.5f / std::tan(FOV / 2) * 1.1f;
	}
}

void Meadow::textures(video::IVideoDriver *driver)
{
	for (video::ITexture *t : m_textures)
		driver->removeTexture(t);
	m_textures.clear();
	m_driver = driver;
	for (size_t i = 0; i < m_show.sprites.size(); i++) {
		const ::herbgen::Image &s = m_show.sprites[i];
		std::vector<u8> bgra(s.rgba.size());
		for (size_t p = 0; p < s.rgba.size(); p += 4) {
			bgra[p] = s.rgba[p + 2];
			bgra[p + 1] = s.rgba[p + 1];
			bgra[p + 2] = s.rgba[p];
			bgra[p + 3] = s.rgba[p + 3];
		}
		video::IImage *image = driver->createImageFromData(video::ECF_A8R8G8B8, core::dimension2du(s.width, s.height), bgra.data(), false);
		m_textures.push_back(driver->addTexture(("herbgen lab " + std::to_string(m_version) + "/" + std::to_string(i)).c_str(), image));
		image->drop();
	}
	m_stale = false;
}

namespace {

shell::Quads::Mesh turf(float half, u64 version)
{
	shell::Quads::Mesh m;
	m.version = version;
	const video::SColor a(255, 96, 140, 62), b(255, 88, 130, 56), earth(255, 110, 80, 54);
	const int n = (int)std::lround(half * 2 / QUARTER);
	for (int i = 0; i < n; i++)
		for (int j = 0; j < n; j++) {
			const float x = -half + i * QUARTER, z = -half + j * QUARTER;
			// whole blocks a little darker at their edges, so the metre reads among the quarters
			const bool edge = i % 4 == 0 || j % 4 == 0;
			video::SColor c = (i + j) % 2 ? a : b;
			if (edge)
				c.set(255, c.getRed() * 9 / 10, c.getGreen() * 9 / 10, c.getBlue() * 9 / 10);
			m.quads.push_back({ { v3f(x, 0, z), v3f(x, 0, z + QUARTER), v3f(x + QUARTER, 0, z + QUARTER), v3f(x + QUARTER, 0, z) },
				v3f(0, 1, 0), { c, c, c, c } });
		}
	const float d = 1;
	const v3f sides[4][4] = {
		{ v3f(-half, -d, -half), v3f(-half, 0, -half), v3f(half, 0, -half), v3f(half, -d, -half) },
		{ v3f(half, -d, half), v3f(half, 0, half), v3f(-half, 0, half), v3f(-half, -d, half) },
		{ v3f(-half, -d, half), v3f(-half, 0, half), v3f(-half, 0, -half), v3f(-half, -d, -half) },
		{ v3f(half, -d, -half), v3f(half, 0, -half), v3f(half, 0, half), v3f(half, -d, half) },
	};
	const v3f normals[4] = { v3f(0, 0, -1), v3f(0, 0, 1), v3f(-1, 0, 0), v3f(1, 0, 0) };
	for (int s = 0; s < 4; s++)
		m.quads.push_back({ { sides[s][0], sides[s][1], sides[s][2], sides[s][3] }, normals[s], { earth, earth, earth, earth } });
	return m;
}

} // namespace

} // namespace lab::herbgen
