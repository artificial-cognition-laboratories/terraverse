// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/march/pass.h"
#include "src/client/render/map/march/drawn.h"
#include "src/client/render/gputime/gputime.h"
#include "src/client/render/shaders/shader.h"
#include "src/client/views/game/shadows/layer.h"
#include "src/client/render/map/detail/sight.h"
#include "library/platform/trace/trace.h"
#include "src/engine/platform/settings/settings.h"
#include <CMeshBuffer.h>
#include <IVideoDriver.h>
#include <algorithm>
#include <optional>

namespace march {

namespace {
// The boxes its columns stand in: the block cut in PARTS² squares, each a node over it (a top rising into the next
// block's lowest node), its part's index in its colour; the vertex shader brings each one's floor
// and top to its ground's (Drawn::spans)
scene::SMeshBuffer *boxOf()
{
	auto *box = new scene::SMeshBuffer();
	const f32 part = BS * PART / STEPS, top = (MAP_BLOCKSIZE + 0.5f) * BS;
	// each face's two triangles (wound to face out: drawn from inside, front faces culled)
	static const u16 FACES[6][4] = { { 0, 2, 3, 1 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 }, { 2, 6, 7, 3 }, { 0, 4, 6, 2 }, { 1, 3, 7, 5 } };
	for (int p = 0; p < PARTS * PARTS; p++) {
		const f32 x = -0.5f * BS + (p % PARTS) * part, z = -0.5f * BS + (p / PARTS) * part;
		const u16 first = (u16)box->Vertices->Data.size();
		for (int k = 0; k < 8; k++)
			box->Vertices->Data.emplace_back(v3f(k & 1 ? x + part : x, k & 2 ? top : -0.5f * BS, k & 4 ? z + part : z),
					v3f(0, 1, 0), video::SColor(255, p, p, p), v2f(0, 0)); // (the part in the colour: texture
					// coordinates aren't passed to every GL path, and every box read part 0)
		for (const auto &f : FACES)
			for (u16 i : { f[0], f[1], f[2], f[2], f[3], f[0] })
				box->Indices->Data.push_back(first + i);
	}
	box->recalculateBoundingBox();
	box->setHardwareMappingHint(scene::EHM_STATIC);
	return box;
}
} // namespace

// The rule each pixel's level is picked by (detail::Sight): a voxel's edge, blocks, is this times its distance
class Pass::Sight : public IShaderUniformSetterRC
{
public:
	float ratio = 0;
	float pixel = 0;          // a pixel's size, nodes, a node away: how sharp a texture is wherever the ray met it
	const float *spans = nullptr; // each part's box: its floor and top, sixteenths (the block's, set before it's drawn)
	float steps = 0;          // ground_steps: how much of a gentle step's side shade is kept (0–1)
	float tint = 0;           // ground_voxel_tint: each column's brightness, ± this (0–0.1)
	float debug = 0;          // ground_march_debug: each pixel tinted by its level, to tell the marched ground apart
	void onSetUniforms(video::IMaterialRendererServices *services) override
	{
		m_ratio.set(&ratio, services);
		m_pixel.set(&pixel, services);
		m_spans.set(spans, services);
		m_debug.set(&debug, services);
		m_steps.set(&steps, services);
		m_tint.set(&tint, services);
	}

private:
	CachedPixelShaderSetting<float> m_ratio{ "sightRatio" };
	CachedPixelShaderSetting<float> m_pixel{ "pixelSize" };
	CachedVertexShaderSetting<float, 2 * PARTS * PARTS> m_spans{ "spans" }; // (as the driver names an array: not "spans[0]")
	CachedPixelShaderSetting<float> m_debug{ "marchDebug" };
	CachedPixelShaderSetting<float> m_steps{ "stepShade" };
	CachedPixelShaderSetting<float> m_tint{ "voxelTint" };
};

Pass::Pass(Opts o) :
	o(o), m_inside(way(o.shaders, From::Inside, Count::No)), m_outside(way(o.shaders, From::Outside, Count::No)), m_box(boxOf())
{}

Pass::Way Pass::way(IShaderSource &shaders, From from, Count count)
{
	Way w{ irr_ptr<Sight>(new Sight()), {} };
	ShaderConstants constants;
	if (from == From::Outside)
		constants["MARCH_FROM_OUTSIDE"] = 1;
	if (count == Count::Census)
		constants["MARCH_CENSUS"] = 1;
	const u32 shader = shaders.getShader("ground_march", constants, video::EMT_SOLID, w.sight.get());
	video::SMaterial &m = w.material;
	m.MaterialType = shaders.getShaderInfo(shader).material;
	m.BackfaceCulling = from == From::Outside;
	m.FrontfaceCulling = from == From::Inside;
	m.FogEnable = true;
	m.forEachTexture([](auto &tex) {
		tex.MinFilter = video::ETMINF_NEAREST_MIPMAP_NEAREST;
		tex.MagFilter = video::ETMAGF_NEAREST;
	});
	// (the tiles mipmapped as the map's: the shader picks the level)
	m.TextureLayers[0].MinFilter = video::ETMINF_LINEAR_MIPMAP_LINEAR;
	return w;
}

Pass::~Pass()
{
	m_box->drop();
}

void Pass::add(const core::matrix4 &world, const Drawn &drawn)
{
	m_ones.push_back({ world * drawn.place(), &drawn });
}

void Pass::draw(video::IVideoDriver *driver, const Frame &frame)
{
	const detail::Sight sight = detail::Sight::of(frame.screen_h, frame.fov_y, o.voxel_pixels);
	const bool census = g_settings->getBool("ground_march_census");
	if (census && !m_counted)
		m_counted.reset(new Counted{ Census(), way(o.shaders, From::Inside, Count::Census), way(o.shaders, From::Outside, Count::Census) });
	Way &inside_way = census ? m_counted->inside : m_inside, &outside_way = census ? m_counted->outside : m_outside;
	for (Way *w : { &inside_way, &outside_way }) {
		Sight &s = *w->sight;
		s.ratio = sight.pixels / sight.scale;
		s.pixel = 1 / sight.scale;
		s.debug = g_settings->getBool("ground_march_debug") ? 1 : 0;
		// (read each frame: the settings' sliders show at once)
		s.steps = std::clamp(g_settings->getFloat("ground_steps"), 0.f, 100.f) / 100;
		s.tint = std::clamp(g_settings->getFloat("ground_voxel_tint"), 0.f, 10.f) / 100;
		// the shadow map, on its layer as the map's own materials have it (clientmap.cpp)
		shadows::layer(w->material, frame.shadows);
	}
	trace::count("Ground march: blocks drawn [#]", (double)m_ones.size(), trace::Fold::Last);
	if (m_ones.empty())
		return;
	if (census)
		m_counted->census.begin();
	std::optional<gpu::Zone> gpu;
	gpu.emplace("Map: ground marched");
	// nearest first: what's nearer is in the depth before the boxes behind it, which then aren't marched
	const auto far = [&](const One &one) { return one.world.getTranslation().getDistanceFromSQ(frame.eye); };
	std::sort(m_ones.begin(), m_ones.end(), [&](const One &a, const One &b) { return far(a) < far(b); });
	size_t inside = 0;
	for (const One &one : m_ones) {
		const bool in = Pass::inside(one, frame.eye);
		inside += in;
		drawOne(driver, in ? inside_way : outside_way, one);
	}
	gpu.reset();
	if (census)
		report(m_counted->census.read());
	trace::count("Ground march: blocks drawn from inside [#]", (double)inside, trace::Fold::Last);
	m_ones.clear();
}

// The census's counts, as counters (bun perf:march reads them from the frame's)
void Pass::report(const Census::Counts &c) const
{
	trace::count("Ground march census: fragments [#]", double(c.fragments), trace::Fold::Last);
	trace::count("Ground march census: outside the box [#]", double(c.outside), trace::Fold::Last);
	trace::count("Ground march census: hit [#]", double(c.hit), trace::Fold::Last);
	trace::count("Ground march census: missed [#]", double(c.missed), trace::Fold::Last);
	trace::count("Ground march census: steps [#]", double(c.steps), trace::Fold::Last);
	trace::count("Ground march census: nodes passed over [#]", double(c.skips), trace::Fold::Last);
}

bool Pass::inside(const One &one, v3f eye)
{
	core::matrix4 to_local;
	if (!one.world.getInverse(to_local))
		return true; // (no frame to tell by: marched from inside, every pixel, as it always was)
	v3f e = eye;
	to_local.transformVect(e);
	// the box (BS, node 0's middle at 0: its floor and top the ground's), and a block round it: the near plane a
	// tenth of a block off, and a box's corner on screen's edge
	constexpr f32 MARGIN = 1.0f * BS;
	const f32 lo = -0.5f * BS - MARGIN, hi = (MAP_BLOCKSIZE - 0.5f) * BS + MARGIN;
	const f32 floor = (one.drawn->low() / 16.0f - 0.5f) * BS - MARGIN, top = (one.drawn->high() / 16.0f - 0.5f) * BS + MARGIN;
	return e.X >= lo && e.X <= hi && e.Z >= lo && e.Z <= hi && e.Y >= floor && e.Y <= top;
}

void Pass::drawOne(video::IVideoDriver *driver, Way &w, const One &one)
{
	video::SMaterial &m = w.material;
	m.setTexture(0, one.drawn->tiles());
	m.setTexture(1, one.drawn->heights());
	m.setTexture(2, one.drawn->looks());
	m.setTexture(4, one.drawn->light()); // (3 is the shadow map's: ShadowRenderer::TEXTURE_LAYER_SHADOW)
	driver->setMaterial(m);
	driver->setTransform(video::ETS_WORLD, one.world);
	w.sight->spans = one.drawn->spans().data();
	driver->drawMeshBuffer(m_box);
}

} // namespace march
