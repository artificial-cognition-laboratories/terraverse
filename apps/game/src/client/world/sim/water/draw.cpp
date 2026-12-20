// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/sim/water/draw.h"
#include "library/platform/trace/trace.h"
#include "src/client/world/sim/water/grid.h"
#include "src/client/world/sim/water/parts.h"
#include "src/client/world/sim/water/shallow.h"
#include "src/client/views/game/water/liquidlook.h"
#include "src/client/render/map/clientmap.h"
#include "src/client/render/shaders/shader.h"
#include "src/engine/platform/base/exceptions.h"
#include <CMeshBuffer.h>
#include <ICameraSceneNode.h>
#include <IImage.h>
#include <ISceneManager.h>
#include <ITexture.h>
#include <IVideoDriver.h>
#include <SViewFrustum.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace liquids {

// What the shader needs for the tile it's drawing
struct WaterDraw
{
	float grid[4] = {};   // scene x, y, z of the grid's corner at its base; columns a side
	float tile[4] = {};   // first column x, z; tops' mean; light
	float colour[4] = {}; // the liquid's, 0..1; columns a node
};

namespace {

const float CURRENT_MOST = 4; // nodes/s: a current drawn at most (a splash's wake is brief and fast)

class WaterUniforms : public IShaderUniformSetterRC
{
public:
	explicit WaterUniforms(std::shared_ptr<const WaterDraw> draw) : m_draw(std::move(draw)) {}
	void onSetUniforms(video::IMaterialRendererServices *services) override
	{
		m_grid.set(m_draw->grid, services);
		m_tile.set(m_draw->tile, services);
		m_colour.set(m_draw->colour, services);
	}

private:
	std::shared_ptr<const WaterDraw> m_draw;
	CachedVertexShaderSetting<float, 4> m_grid{ "waterGrid" };
	CachedVertexShaderSetting<float, 4> m_tile{ "waterTile" };
	CachedVertexShaderSetting<float, 4> m_colour{ "waterColour" };
};

// A tile's shape: per column a top and four sides, each raised by the shader
scene::SMeshBuffer *tileShape()
{
	auto *shape = new scene::SMeshBuffer();
	auto &vertices = shape->Vertices->Data;
	auto &indices = shape->Indices->Data;
	for (int c = 0; c < 256; c++) {
		const float x = c % 16, z = c / 16;
		const v3f corners[5][4] = {
			{ { x, 1, z }, { x, 1, z + 1 }, { x + 1, 1, z + 1 }, { x + 1, 1, z } },         // top
			{ { x + 1, 0, z }, { x + 1, 1, z }, { x + 1, 1, z + 1 }, { x + 1, 0, z + 1 } }, // +x
			{ { x, 0, z + 1 }, { x, 1, z + 1 }, { x, 1, z }, { x, 0, z } },                 // −x
			{ { x + 1, 0, z + 1 }, { x + 1, 1, z + 1 }, { x, 1, z + 1 }, { x, 0, z + 1 } }, // +z
			{ { x, 0, z }, { x, 1, z }, { x + 1, 1, z }, { x + 1, 0, z } },                 // −z
		};
		for (int f = 0; f < 5; f++) {
			const u16 first = u16(vertices.size());
			const v3f normal = f == 0 ? v3f(0, 1, 0) : v3f(SIDES[f - 1].X, 0, SIDES[f - 1].Z);
			for (const v3f &corner : corners[f])
				vertices.emplace_back(corner, normal, video::SColor(255, 255, 255, 255), v2f(f, c));
			for (u16 i : { 0, 1, 2, 2, 3, 0 })
				indices.push_back(first + i);
		}
	}
	shape->setHardwareMappingHint(scene::EHM_STATIC);
	shape->recalculateBoundingBox();
	return shape;
}

// A level tile's one top (face 5), its depth read at its middle column
scene::SMeshBuffer *wholeShape()
{
	auto *whole = new scene::SMeshBuffer();
	for (const v3f &corner : { v3f(0, 1, 0), v3f(0, 1, 16), v3f(16, 1, 16), v3f(16, 1, 0) })
		whole->Vertices->Data.emplace_back(corner, v3f(0, 1, 0), video::SColor(255, 255, 255, 255), v2f(5, 8 * 16 + 8));
	for (u16 i : { 0, 1, 2, 2, 3, 0 })
		whole->Indices->Data.push_back(i);
	whole->setHardwareMappingHint(scene::EHM_STATIC);
	whole->recalculateBoundingBox();
	return whole;
}

} // namespace

Draw::Draw(Opts o) :
	m_smgr(o.smgr), m_ndef(o.ndef), m_grid(o.grid), m_look(o.look), m_material(o.material),
	m_draw(std::make_shared<WaterDraw>()), m_uniforms(make_irr<WaterUniforms>(m_draw))
{
	video::IVideoDriver *driver = m_smgr->getVideoDriver();
	// (premultiplied: what it mirrors and glints is added over what's under it, and how much of that shows is its depth's)
	const u32 shader = o.shaders->getShader("liquid_shader", ShaderConstants{}, video::EMT_ONETEXTURE_BLEND,
			m_uniforms.get());
	m_material.MaterialType = o.shaders->getShaderInfo(shader).material;
	m_material.MaterialTypeParam = video::pack_textureBlendFunc(video::EBF_ONE, video::EBF_ONE_MINUS_SRC_ALPHA);
	m_material.FogEnable = false; // the shader fogs
	m_material.TextureLayers[0].MinFilter = video::ETMINF_NEAREST_MIPMAP_NEAREST;
	m_material.TextureLayers[0].MagFilter = video::ETMAGF_NEAREST;
	m_material.TextureLayers[1].MinFilter = video::ETMINF_NEAREST_MIPMAP_NEAREST;
	m_material.TextureLayers[1].MagFilter = video::ETMAGF_NEAREST;
	const bool mipmaps = driver->getTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS);
	driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, false);
	video::IImage *image = driver->createImage(video::ECF_A32B32G32R32F, core::dimension2du(m_grid.cols, m_grid.cols));
	m_heights = driver->addTexture("liquids_fine", image);
	image->drop();
	video::IImage *currents = driver->createImage(video::ECF_G32R32F, core::dimension2du(m_grid.cols, m_grid.cols));
	m_currents = driver->addTexture("liquids_currents", currents);
	currents->drop();
	driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, mipmaps);
	if (!m_heights || !m_currents)
		throw BaseException("liquids: the driver made no float texture for the water's heights or currents");
	m_heights->grab();
	m_currents->grab();
	m_texels.assign(size_t(m_grid.cols) * m_grid.cols * 4, NONE_TEXEL);
	m_current_texels.assign(size_t(m_grid.cols) * m_grid.cols * 2, 0.0f);
	m_shape = tileShape();
	m_whole = wholeShape();
}

Draw::~Draw()
{
	m_shape->drop();
	m_whole->drop();
	m_smgr->getVideoDriver()->removeTexture(m_heights);
	m_heights->drop();
	m_smgr->getVideoDriver()->removeTexture(m_currents);
	m_currents->drop();
}

void Draw::moved()
{
	m_kinds.assign(m_grid.tile.size(), Kind::None); // (sized as the grid is: it has no tiles till it's first placed)
	std::fill(m_texels.begin(), m_texels.end(), NONE_TEXEL);
	std::fill(m_current_texels.begin(), m_current_texels.end(), 0.0f);
	dirty(0, m_grid.cols);
}

void Draw::texels()
{
	TF_ZONE("Water thread: texels");
	Grid &g = m_grid;
	for (int t = 0; t < g.tiles * g.tiles; t++) {
		Tile &k = g.tile[t];
		if (!k.known)
			continue; // (looked at again after a climb, it's still drawn as it was meanwhile)
		if ((k.awake || k.easing) && settle(t))
			k.drawn = false;
		if (k.awake && k.drawn)
			surfaceTexels(t); // (rippling under its sixteenths, moving or not)
		if (k.drawn)
			continue;
		settle(t);
		tileTexels(t);
	}
}

// Its tile's rows of the texture, to upload
void Draw::dirtyTile(int t)
{
	const int z = (t / m_grid.tiles) * 16;
	dirty(z, z + 16);
}

void Draw::collect(ClientMap &map)
{
	TF_ZONE("Water: collect");
	Grid &g = m_grid;
	const s32 base = g.origin.Y * 16;
	const int per = g.per();
	for (const int t : m_unlit) {
		Tile &tile = g.tile[t];
		if (!tile.wet)
			continue;
		// lit by the air just over its highest top, the brightest of a few places in it
		// (one place at its mean height was often inside the shore's sand: black)
		const s16 y = s16(std::floor((tile.high + base) / 16.0f));
		float shade = 0;
		for (const v2s16 at : { v2s16(per / 2, per / 2), v2s16(0, 0), v2s16(per - 1, 0), v2s16(0, per - 1), v2s16(per - 1, per - 1) })
			shade = std::max(shade, light::open(map, m_ndef,
					v3s16(g.origin.X + (t % g.tiles) * per + at.X, y, g.origin.Z + (t / g.tiles) * per + at.Y)));
		tile.shade = shade;
	}
	m_unlit.clear();
	m_shown.placed = g.placed;
	m_shown.origin = g.origin;
	m_shown.tiles = g.tile;
	m_shown.kinds = m_kinds;
	if (m_rows_hi > m_rows_lo) {
		// (only the rows written: written whole, never read back from the GPU first, which cost tens of ms)
		const size_t row = size_t(m_grid.cols) * 4;
		m_heights->writeRows(u32(m_rows_lo), u32(m_rows_hi - m_rows_lo), m_texels.data() + size_t(m_rows_lo) * row);
		m_currents->writeRows(u32(m_rows_lo), u32(m_rows_hi - m_rows_lo), m_current_texels.data() + size_t(m_rows_lo) * m_grid.cols * 2);
		m_rows_lo = m_rows_hi = 0;
	}
}

// Where each column's top is drawn, on a sixteenth, moving only when its
// water's well past it (still water stays still on screen); any water at
// all is a sixteenth deep at least (a puddle thinner than the grid is a
// sheet, not specks)
bool Draw::settle(int t)
{
	Grid &g = m_grid;
	bool moved = false;
	const int first = g.firstOf(t);
	for (int cz = 0; cz < 16; cz++)
		for (int cx = 0; cx < 16; cx++) {
			const int c = first + cz * g.cols + cx;
			s32 &shown = g.shown[c];
			const s32 was = shown;
			if (g.floor[c] == NONE) {
				shown = NONE;
				moved = moved || was != NONE;
				continue;
			}
			shown = shallow::topShown(shown, g.floor[c], g.depth(c), NONE);
			moved = moved || shown != was;
		}
	return moved;
}

// A tile's columns' surfaces, foam and currents into their textures: each surface unsnapped (sixteenths over the
// grid's base), what the light follows; its current, its river's and its wake's
void Draw::surfaceTexels(int t)
{
	Grid &g = m_grid;
	const int first = g.firstOf(t);
	const float base = g.origin.Y * 16.0f;
	const auto top = [&](int c) { return g.depth(c) <= 0 ? -1e9f : g.surface(c); };
	for (int cz = 0; cz < 16; cz++)
		for (int cx = 0; cx < 16; cx++) {
			const int c = first + cz * g.cols + cx, gx = c % g.cols, gz = c / g.cols;
			const std::array<float, 4> beside = { gx + 1 < g.cols ? top(c + 1) : -1e9f, gx > 0 ? top(c - 1) : -1e9f,
				gz + 1 < g.cols ? top(c + g.cols) : -1e9f, gz > 0 ? top(c - g.cols) : -1e9f };
			const look::Surface s = look::surface(top(c), beside, 1.0f / g.res, g.out[c], g.depth(c));
			const bool stirred = m_look.view == View::Disturbance;
			m_texels[c * 4 + 2] = g.depth(c) <= 0 ? NONE_TEXEL : g.surface(c) * 16 - base;
			m_texels[c * 4 + 3] = stirred ? std::min(1.0f, std::fabs(g.eta[c]) * 16) : s.foam;
			// (a wake's: what flows out of it each way over how deep it is; at most a fast river's)
			const auto &out = g.out[c];
			const float deep = std::max(g.depth(c), 0.05f);
			m_current_texels[c * 2] = std::clamp(g.vel[c][0] + (out[0] - out[1]) / deep, -CURRENT_MOST, CURRENT_MOST);
			m_current_texels[c * 2 + 1] = std::clamp(g.vel[c][1] + (out[2] - out[3]) / deep, -CURRENT_MOST, CURRENT_MOST);
		}
	dirtyTile(t);
}

// A tile's columns into the height texture: each top and ground, over the grid's base
void Draw::tileTexels(int t)
{
	Grid &g = m_grid;
	Tile &tile = g.tile[t];
	tile.drawn = true;
	const s32 base = g.origin.Y * 16;
	const int first = g.firstOf(t);
	float mean = 0;
	int wet = 0;
	s32 one = g.shown[first];
	float low = 1e9f, high = -1e9f;
	bool level = true;
	for (int cz = 0; cz < 16; cz++)
		for (int cx = 0; cx < 16; cx++) {
			const int c = first + cz * g.cols + cx;
			const s32 shown = g.shown[c], floor = g.floor[c];
			m_texels[c * 4] = shown == NONE ? NONE_TEXEL : float(shown - base);
			m_texels[c * 4 + 1] = floor == NONE ? NONE_TEXEL : float(floor - base);
			level = level && shown == one && shown != NONE && shown - floor >= 16; // deep: shaded alike either way
			if (shown != NONE) {
				if (!wet)
					m_kinds[t] = g.kind[c];
				mean += shown - base;
				wet++;
				high = std::max(high, float(shown - base));
				low = std::min(low, float(floor - base));
			}
		}
	surfaceTexels(t);
	tile.low = low - 16; // a side stands down to its neighbour's ground, which may be lower
	tile.high = high;
	tile.wet = wet > 0;
	tile.level = level;
	if (wet) {
		tile.mean = mean / wet;
		m_unlit.push_back(t); // (its light's the map's: read on the main thread, collect)
	}
	dirtyTile(t);
}

// The grid's wet tiles: a level one whose neighbours stand no lower as one
// quad, the rest column by column; only where the camera's looking
void Draw::render(video::IVideoDriver *driver, v3s16 offset)
{
	const Grid &g = m_grid; // (only its sizes, which never change: the rest is the water's thread's, m_shown)
	if (!m_shown.placed || m_shown.tiles.empty())
		return;
	driver->setTransform(video::ETS_WORLD, core::matrix4());
	m_draw->grid[0] = (m_shown.origin.X - 0.5f - offset.X) * BS;
	m_draw->grid[1] = (m_shown.origin.Y - 0.5f - offset.Y) * BS;
	m_draw->grid[2] = (m_shown.origin.Z - 0.5f - offset.Z) * BS;
	m_draw->grid[3] = g.cols;
	m_draw->colour[3] = g.res;
	m_material.TextureLayers[0].Texture = m_heights;
	m_material.TextureLayers[1].Texture = m_currents;
	const int per = g.per();
	const scene::SViewFrustum *frustum = m_smgr->getActiveCamera()->getViewFrustum();
	for (int t = 0; t < int(m_shown.tiles.size()); t++) {
		const Tile &tile = m_shown.tiles[t];
		if (!tile.wet || !tile.drawn)
			continue;
		const int tx = t % g.tiles, tz = t / g.tiles;
		const v3f lo(m_draw->grid[0] + tx * per * BS, m_draw->grid[1] + tile.low / 16 * BS, m_draw->grid[2] + tz * per * BS);
		const aabb3f box(lo, lo + v3f(per * BS, (tile.high - tile.low) / 16 * BS, per * BS));
		bool seen = true;
		for (int i = 0; i < scene::SViewFrustum::VF_PLANE_COUNT && seen; i++)
			seen = box.classifyPlaneRelation(frustum->planes[i]) != core::ISREL3D_FRONT;
		if (!seen)
			continue;
		bool whole = tile.level && !tile.awake; // (awake: it may be rippling)
		for (int s = 0; s < 4 && whole; s++) {
			const int nx = tx + SIDES[s].X, nz = tz + SIDES[s].Z;
			if (nx < 0 || nx >= g.tiles || nz < 0 || nz >= g.tiles)
				continue;
			const Tile &n = m_shown.tiles[nz * g.tiles + nx];
			whole = n.drawn && n.level && n.mean >= tile.mean;
		}
		m_draw->tile[0] = tx * 16;
		m_draw->tile[1] = tz * 16;
		m_draw->tile[2] = tile.mean;
		m_draw->tile[3] = tile.shade;
		const std::array<float, 3> colour = colourOf(tile, t < int(m_shown.kinds.size()) ? m_shown.kinds[t] : Kind::None);
		m_draw->colour[0] = colour[0];
		m_draw->colour[1] = colour[1];
		m_draw->colour[2] = colour[2];
		driver->setMaterial(m_material);
		driver->drawMeshBuffer(whole ? m_whole : m_shape);
	}
}

// A tile's colour as it's drawn: its liquid's, or what the debugger's view shows of it
std::array<float, 3> Draw::colourOf(const Tile &k, Kind kind) const
{
	// by Kind: none, the sea, a river, a lake, a fill
	static constexpr std::array<float, 3> KINDS[] = {
		{ 0.5f, 0.5f, 0.5f }, { 0.1f, 0.15f, 0.55f }, { 0.1f, 0.85f, 0.95f }, { 0.2f, 0.8f, 0.3f }, { 1.0f, 0.55f, 0.1f } };
	switch (m_look.view) {
	case View::Water:
		return { k.r / 255.0f, k.g / 255.0f, k.b / 255.0f };
	case View::Disturbance:
		return { 0.08f, 0.1f, 0.18f };
	case View::Kinds:
		return KINDS[int(kind)];
	case View::Running:
		return k.awake ? std::array<float, 3>{ 0.95f, 0.2f, 0.2f }
				: k.easing ? std::array<float, 3>{ 0.95f, 0.85f, 0.15f } : std::array<float, 3>{ 0.15f, 0.3f, 0.9f };
	}
	throw BaseException("liquids: a view with no colour");
}

} // namespace liquids
