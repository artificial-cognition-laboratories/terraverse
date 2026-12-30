// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/gputime/gputime.h"
#include "library/platform/trace/trace.h"
#include "src/client/views/game/far/view.h"
#include "src/client/views/game/far/draw_state.h"
#include "src/client/views/game/far/batch/batch.h"
#include "src/client/views/game/far/batch/cull.h"
#include "src/client/views/game/far/batch/seen.h"
#include "src/client/views/game/far/batch/pixels.h"
#include "src/client/views/game/far/batch/shapes.h"
#include "src/client/views/game/far/edge.h"
#include "src/client/views/game/far/placed.h"
#include "src/engine/platform/system/log.h"
#include <atomic>
#include "src/client/views/game/far/tiles/mask.h"
#include "src/client/views/game/far/land/mesh.h"
#include "src/client/views/game/far/tiles/tiles.h"
#include "src/client/views/game/far/tiles/boxes.h"
#include "src/client/views/game/sky/atlas_view.h"
#include "src/client/views/game/camera.h"
#include "src/client/render/map/detail/sight.h"
#include "src/client/render/renderingengine.h"
#include "src/client/render/map/clientmap.h"
#include "src/client/render/shaders/shader.h"
#include "src/client/render/textures/texturesource.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/system/profiler.h"
#include "src/engine/platform/settings/settings.h"
#include "library/universe/space/system/system.h"
#include <ICameraSceneNode.h>
#include <SViewFrustum.h>
#include <ISceneManager.h>
#include <IVideoDriver.h>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace far {

// The air's depth, in its scale heights: above it the haze has given way
// to the planet seen from above.
static constexpr double AIR_DEPTH = 8;
static void settingChanged(const std::string &, void *data)
{
	static_cast<View *>(data)->readSettings();
}

static const char *const SETTINGS[] = { "far_view", "voxel_pixels", "far_view_max", "far_voxel_pixels", "far_detail_hold", "far_smooth", "far_view_debug_levels", "far_view_debug_mask", "ground_voxel_tint", "plants_leaf_gaps" };

// Far views alive: there should be one (far/view.cpp's constructor says when there's more).
static std::atomic<int> s_alive{ 0 };

View::View(scene::ISceneManager *smgr, IShaderSource *ssrc, ITextureSource *tsrc,
		const NodeDefManager *ndef, const Horizon &horizon, const planet::Atlas &atlas, int body, frame::Budget &shared) :
	scene::ISceneNode(smgr->getRootSceneNode(), smgr, -1),
	m_water_level(horizon.water_level),
	m_radius(atlas.body(body).params().radius),
	m_grids(atlas.body(body).grids()),
	m_palette(std::make_unique<Palette>(Palette::live(ndef, tsrc, blocksIn(horizon.content)))),
	m_grain(Grain::boot({ /* driver */ smgr->getVideoDriver(), /* tsrc */ tsrc, /* ndef */ ndef, /* blocks */ blocksIn(horizon.content) })),
	m_mask(std::make_unique<Mask>(smgr->getVideoDriver(), atlas, body)),
	m_shapes(std::make_unique<Shapes>()),
	m_tiles(std::make_unique<Tiles>(Tiles::Opts{ /* atlas */ atlas, /* body */ body, /* horizon */ horizon, /* palette */ *m_palette,
		/* threads */ Tiles::threadsFor(0.5f), /* driver */ smgr->getVideoDriver(), /* budget */ nullptr, /* system */ "Far view", /* paint */ Tiles::Paint::Never, /* shared */ &shared,
		/* boxes */ true, /* grain */ m_grain.get(), /* shapes */ m_shapes.get(), /* near */ [this](const TileKey &k) { return near(k); }, /* forehand */ true,
		/* keep */ (size_t)std::clamp(g_settings->getU32("far_view_memory"), 64u, 4096u) << 20 })), // half the machine: the horizon is what a world is first seen by
	m_state(std::make_shared<DrawState>()),
	m_batch(std::make_unique<Batch>(Batch::Opts{ .driver = smgr->getVideoDriver(), .shapes = *m_shapes })),
	m_cull(std::make_unique<Cull>(Cull::Opts{ .driver = smgr->getVideoDriver() })),
	m_seen(std::make_unique<Seen>(Seen::Opts{ .driver = smgr->getVideoDriver() })),
	m_pixels_shaded(g_settings->getBool("far_view_count_pixels")
			? std::make_unique<Pixels>(Pixels::Opts{ .driver = smgr->getVideoDriver() }) : nullptr)
{
	// one horizon a world: a second alive is a view kept past its WorldView (each holds a Tiles, up to a GB)
	if (++s_alive > 1)
		errorstream << "far: " << s_alive << " far views alive at once (body " << body << "): one wasn't let go" << std::endl;
	m_uniforms = make_irr<Uniforms>(m_state);
	smgr->setPassHook(this, [this](scene::E_SCENE_NODE_RENDER_PASS pass, bool begins) { onPass(pass, begins); });
	// every tile drawn in a few calls (far/batch): each its instance's place, its record and shape in storage buffers
	ShaderConstants constants;
	constants["USE_INSTANCING"] = 1;
	constants["USE_STORAGE_BUFFERS"] = 1;
	if (m_pixels_shaded)
		constants["FAR_COUNT"] = 1; // (its counter only when asked: a buffer written keeps the depth tested late)
	u32 shader = ssrc->getShader("far_globe_shader", constants, video::EMT_SOLID, m_uniforms.get());
	m_material.MaterialType = ssrc->getShaderInfo(shader).material;
	// the same, its depth tested before it's shaded, for what's clear of every discard (view_draw.cpp: early)
	constants["FAR_EARLY"] = 1;
	// (its own setter: a setter keeps the uniforms' places in the first program it served)
	m_early_uniforms = make_irr<Uniforms>(m_state);
	m_early_type = ssrc->getShaderInfo(ssrc->getShader("far_globe_shader", constants, video::EMT_SOLID, m_early_uniforms.get())).material;
	// and its depth alone, every discard kept: drawn first, so the shading after runs once a pixel (view_draw.cpp)
	constants.erase("FAR_EARLY");
	constants["FAR_DEPTH"] = 1;
	m_depth_uniforms = make_irr<Uniforms>(m_state);
	m_depth_type = ssrc->getShaderInfo(ssrc->getShader("far_globe_shader", constants, video::EMT_SOLID, m_depth_uniforms.get())).material;
	m_material.BackfaceCulling = false;
	m_material.FogEnable = false; // the shader fogs to the horizon itself
	// (no mipmaps: the grain's array has none, and sampled as though it had, it was incomplete and read black; the
	// shader fades it out instead, where its texels are under a pixel)
	m_material.UseMipMaps = false;
	m_material.TextureLayers[3].MinFilter = video::ETMINF_NEAREST_MIPMAP_NEAREST;
	m_material.TextureLayers[3].MagFilter = video::ETMAGF_NEAREST;
	// the mask (far/mask.h): a texel a column, never blended
	video::SMaterialLayer &layer = m_material.TextureLayers[0];
	layer.MinFilter = video::ETMINF_NEAREST_MIPMAP_NEAREST;
	layer.MagFilter = video::ETMAGF_NEAREST;
	layer.TextureWrapU = video::ETC_CLAMP_TO_EDGE;
	layer.TextureWrapV = video::ETC_CLAMP_TO_EDGE;

	// drawn whatever the camera looks at: the tiles surround it
	setAutomaticCulling(scene::EAC_OFF);

	readSettings();
	for (const char *name : SETTINGS)
		g_settings->registerChangedCallback(name, &settingChanged, this);
	infostream << "far view: " << horizon.code << std::endl;
}

View::~View()
{
	SceneManager->setPassHook(this, {});
	--s_alive;
	g_settings->deregisterAllChangedCallbacks(this);
	m_tiles.reset(); // before the palette its workers read
}

void View::readSettings()
{
	m_enabled = g_settings->getBool("far_view");
	// its own, never coarser than the near world's: voxel_pixels also sets where the near world's whole blocks end
	// (camera.cpp), and finer there is four times the blocks; the far view's level 0 meets them either way (sprint 153)
	m_pixels = std::min(g_settings->getFloat("far_voxel_pixels"), g_settings->getFloat("voxel_pixels"));
	m_max = g_settings->getFloat("far_view_max");
	m_hold = 1 + std::clamp(g_settings->getFloat("far_detail_hold"), 0.f, 100.f) / 100; // (Eye::hold)
	m_smooth = g_settings->getBool("far_smooth");
	m_debug_levels = g_settings->getBool("far_view_debug_levels");
	m_round = g_settings->getBool("far_view_round");
	m_depth_first = g_settings->getBool("far_view_depth_first");
	m_state->skip = (float)g_settings->getU32("far_view_skip");
	m_culling = g_settings->getBool("far_view_cull");
	m_debug_mask = g_settings->getBool("far_view_debug_mask");
	m_state->tint = std::clamp(g_settings->getFloat("ground_voxel_tint"), 0.f, 10.f) / 100; // (as the near ground's: march/pass.cpp)
	m_state->leaf_gaps = std::clamp(g_settings->getFloat("plants_leaf_gaps"), 0.f, 1.f); // (as the near crowns are drawn)
}

void View::update(const Camera &camera, ClientMap &map, float near_range, bool range_all,
		std::optional<float> fog_limit, v3f velocity)
{
	const v3f eye = (camera.getCameraNode()->getPosition() + intToFloat(camera.getOffset(), BS)) / BS;
	m_view = map.atlasView();
	const std::optional<planet::Atlas::Frame> frame = m_view ? m_view->eye() : std::nullopt;
	m_showing = false;
	if (!frame)
		return; // the eye has no grid this frame (seam): nothing is drawn from it

	// the eye over the sea, and how high it is
	const terragen::Atlas::Vec &o = frame->origin;
	const double centre = std::sqrt(o.x * o.x + o.y * o.y + o.z * o.z);
	const double r = m_radius, sea = r + m_water_level + 1;
	m_altitude = (float)std::max(centre - sea, 0.0);
	const double h = m_altitude;
	// up through the air the haze gives way to the planet seen from above
	m_share = (float)std::clamp(h / (AIR_DEPTH * terragen::sphere(r).scale_height), 0.0, 1.0);

	// Out to the horizon and no farther: past it the planet hides the land,
	// but for peaks, which show over it as far again as they'd see the
	// eye's sea from (on a small planet a fixed distance is most of the way
	// round: the whole shell drawn, nearly all of it behind the ground).
	// The eye's own horizon is always reached; the setting caps the peaks'.
	const float horizon = (float)std::sqrt(2 * r * h + h * h); // m
	const double peak = Tiles::RELIEF;
	const float over = (float)std::sqrt(2 * r * peak + peak * peak);
	float range = std::min({ horizon + over, std::max(m_max, 1.1f * horizon), (float)(M_PI * r) });
	if (fog_limit)
		range = std::min(range, *fog_limit);
	m_cut = near_range;
	m_range = std::hypot(range, m_altitude);
	m_reach = std::max(range, horizon) * BS + m_altitude * BS;
	m_showing = m_enabled && !range_all && range > m_cut;
	if (!m_showing)
		return;
	m_map = &map; // the mask's made from it as it's drawn (render)

	// a block is a metre: the height counts toward a tile's distance as is
	// A tile splits while its cells are narrower than voxel_pixels would have them:
	// the near meshes' rule (detail/sight.h), so its level 0 (cells of a block) goes
	// on from where the near world's whole blocks end, and each level out doubles.
	// By the distance alone, never past the near world's edge: that jumped as a
	// flight changed tier (Body::nearRange), and tiles chosen by it flipped between
	// whole and split, a coarse one standing over the land and gone again.
	const detail::Sight sight = detail::Sight::of(RenderingEngine::getWindowSize().Y, camera.getFovY(), m_pixels);
	// A tile of level k (cells 2^k blocks, TILE of them across) splits while nearer than
	// sight.reach(k - 1): there the near rule has finer voxels than its cells. So it's
	// drawn from reach(k - 1) to reach(k), as the near meshes draw 2^k there.
	const float split = sight.reach(-1) / (float)TILE;
	m_state->scale = sight.scale;
	// coarser moving fast (splitAt): at once speeding up, back over a second or so slowing down, so the finer tiles
	// come back as they're built rather than all wanted at once
	const float pace = velocity.getLength();
	m_pace = std::max(pace, m_pace * SLOWING);
	const Eye at{ { o.x / centre * sea, o.y / centre * sea, o.z / centre * sea }, m_altitude, 0, range, splitAt(split, m_pace), true };
	Eye moving = at;
	moving.hold = m_hold;
	moving.speed = pace;
	if (pace > 1)
		for (int i = 0; i < 3; i++) {
			const float share = (i == 0 ? velocity.X : i == 1 ? velocity.Y : velocity.Z) / pace;
			moving.heading.x += frame->axes[i].x * share;
			moving.heading.y += frame->axes[i].y * share;
			moving.heading.z += frame->axes[i].z * share;
		}
	if (camera.shot())
		framed(moving, camera, *frame);
	ScopeProfiler timed(g_profiler, "Far view update [us]", SPT_GRAPH_ADD, PRECISION_MICRO);
	m_tiles->update(moving);
	// what it chose (the debugger's counters): stand-ins mean holes the backdrop shows through
	g_profiler->avg("Far view: tiles drawn [#]", m_tiles->drawn().size());
	g_profiler->avg("Far view: stand-ins [#]", m_tiles->behind().size());
	size_t finest = 0;
	for (const Drawn &d : m_tiles->drawn())
		finest += d.key.level == 0;
	g_profiler->avg("Far view: finest tiles drawn [#]", finest); // (boxes even smooth: far_smooth)
	g_profiler->avg("Far view: tiles wanted [#]", m_tiles->pending());
	m_eye = eye;
}

// A shot's lens (client/app/film): only the land it takes in is chosen. A long one wants every tile finer, and all
// round it that was several times the memory of what it saw. By its compass directions alone, whatever its height
// over the land; one that looks near enough straight down sees all round.
void View::framed(Eye &eye, const Camera &camera, const planet::Atlas::Frame &frame) const
{
	constexpr float MARGIN = 1.3f, LEAST = 0.35f; // over what it sees, for where it's turning to
	const v3f look = camera.shot()->look, up = camera.shot()->up, right = up.crossProduct(look).normalize();
	const float high = std::tan(camera.getFovY() / 2), wide = std::tan(camera.getFovX() / 2);
	const v3f level = v3f(look.X, 0, look.Z).normalize(), beside(level.Z, 0, -level.X);
	float most = 0;
	for (const float x : { -wide, wide })
		for (const float y : { -high, high }) {
			const v3f corner = look + right * x + up * y;
			const float ahead = corner.dotProduct(level);
			if (ahead < 0.05f)
				return;
			most = std::max(most, std::abs(corner.dotProduct(beside)) / ahead);
		}
	const auto planet = [&](const v3f &v) {
		Tiling::Vec out{ 0, 0, 0 };
		for (int i = 0; i < 3; i++) {
			const float share = i == 0 ? v.X : i == 1 ? v.Y : v.Z;
			out.x += frame.axes[i].x * share;
			out.y += frame.axes[i].y * share;
			out.z += frame.axes[i].z * share;
		}
		return out;
	};
	eye.look = planet(level);
	eye.right = planet(beside);
	eye.upward = planet(v3f(0, 1, 0));
	eye.wide = most * MARGIN + LEAST;
	eye.high = 1000; // (any height at all)
	// what's chosen goes by the distance it's fine to, squared, and the angle it's seen over: held to what a 28 mm
	// lens takes in at 1080p, a longer one's (or a bigger picture's) cells some pixels wider past that
	constexpr float HIGH = 0.43f, WIDE = HIGH * 16 / 9 * MARGIN + LEAST;
	static const float most_split = detail::Sight::of(1080, 2 * std::atan(HIGH), 2).reach(-1) / (float)TILE;
	eye.split = std::min(eye.split, most_split * std::sqrt(WIDE / eye.wide));
}

bool View::near(const TileKey &key) const
{
	const terragen::Atlas::Grid &g = m_grids.at(key.face);
	return m_mask->covers(key.face, g.low[0] + (int64_t)key.x * key.span(), g.low[1] + (int64_t)key.z * key.span(), key.span());
}

void View::OnRegisterSceneNode()
{
	if (IsVisible && m_showing)
	{
		SceneManager->registerNodeForRendering(this, scene::ESNRP_SKY_BOX);
		// again once the near world's solids are drawn: their depth kept, for the cull (batch/cull.h)
		if (m_culling)
			SceneManager->registerNodeForRendering(this, scene::ESNRP_TRANSPARENT_EFFECT);
	}
	ISceneNode::OnRegisterSceneNode();
}

void View::render()
{
	TF_ZONE("Far view render"); // Terraverse: inside Draw3D, timed (the debugger)
	gpu::Zone gpu("Far view");
	video::IVideoDriver *driver = SceneManager->getVideoDriver();
	scene::ICameraSceneNode *camera = SceneManager->getActiveCamera();
	if (camera && SceneManager->getSceneNodeRenderPass() == scene::ESNRP_TRANSPARENT_EFFECT) {
		// (drawn round the near world, this frame's depth is asked exactly, batch/seen.h: last frame's not needed)
		if (m_round && driver->stencilBits() > 0)
			return;
		TF_ZONE("Far view: cull, near kept");
		gpu::Zone near_gpu("Far view: cull, near kept");
		m_cull->keep(Cull::Depth::Near,
				driver->getTransform(video::ETS_PROJECTION) * driver->getTransform(video::ETS_VIEW),
				camera->getAbsolutePosition());
		return;
	}
	if (!camera || SceneManager->getSceneNodeRenderPass() != scene::ESNRP_SKY_BOX)
		return;
	// with stencil bits, drawn once the near world's solids are, round them (onPass); else here, under them all
	m_deferred = m_round && driver->stencilBits() > 0;
	if (!m_deferred)
		draw(driver, *camera);
}

void View::onPass(scene::E_SCENE_NODE_RENDER_PASS pass, bool begins)
{
	if (!m_deferred || pass != scene::ESNRP_SOLID)
		return;
	video::IVideoDriver *driver = SceneManager->getVideoDriver();
	driver->stencilMark(begins);
	scene::ICameraSceneNode *camera = SceneManager->getActiveCamera();
	if (begins || !camera)
		return;
	TF_ZONE("Far view render");
	gpu::Zone gpu("Far view");
	draw(driver, *camera);
	m_deferred = false;
}

void View::draw(video::IVideoDriver *driver, scene::ICameraSceneNode &cam)
{
	scene::ICameraSceneNode *camera = &cam;
	const v3f origin = camera->getAbsolutePosition() - m_eye * BS; // the scene position of map node (0, 0, 0)
	// The near world's columns as they are now, not at update(): the draw list
	// is made again after it (Game), and a frame behind, a block just drawn by
	// the near world was drawn by this too, its land a few blocks off over it,
	// and one just let go was drawn by neither, a hole.
	m_material.setTexture(0, nullptr); // (the material lets go of the mask's old textures before they go)
	m_material.setTexture(1, nullptr);
	{
		TF_ZONE("Far view: mask");
		m_mask->update(m_map->coverage(), m_planted, (s16)std::floor((m_eye.Y + 0.5f) / MAP_BLOCKSIZE));
		m_open = edge::openFrom(m_map->coverage(), m_eye, m_cut);
	}
	m_state->cut = m_cut * BS;
	m_state->range = m_range * BS;
	m_state->show_mask = m_debug_mask ? 1 : 0;
	m_state->share = m_share;
	m_state->sea = origin.Y + m_water_level * BS;
	m_state->place[0] = m_eye.X;
	m_state->place[1] = m_eye.Z;
	m_state->place[2] = m_altitude;
	m_state->air = (float)terragen::sphere(m_radius).scale_height;
	m_state->water = m_water_level + 1.f;

	// The near world's columns aren't drawn (far/mask.h): it draws them after,
	// and the far land shows wherever it doesn't, a column at a time.
	m_state->layer = m_water_level + 1.49f; // (+½: the land's faces are at its blocks' middles, land/mesh.cpp)
	drawTiles(driver, *camera);
}

} // namespace far
