// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/gputime/gputime.h"
#include "library/trace/trace.h"
#include "src/client/views/game/far/view.h"
#include "src/client/views/game/far/draw_state.h"
#include "src/client/views/game/far/edge.h"
#include "src/shared/platform/system/log.h"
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
#include "src/shared/base/constants.h"
#include "src/shared/base/exceptions.h"
#include "src/shared/platform/system/log.h"
#include "src/shared/map/block/mapblock.h"
#include "src/shared/game/content/nodedef.h"
#include "src/shared/platform/system/profiler.h"
#include "src/shared/platform/settings/settings.h"
#include "library/space/system/planet.h"
#include <ICameraSceneNode.h>
#include <SViewFrustum.h>
#include <ISceneManager.h>
#include <IVideoDriver.h>
#include <algorithm>
#include <cmath>

namespace far {

// The air's depth, in its scale heights: above it the haze has given way
// to the planet seen from above.
static constexpr double AIR_DEPTH = 8;
static void settingChanged(const std::string &, void *data)
{
	static_cast<View *>(data)->readSettings();
}

static const char *const SETTINGS[] = { "far_view", "voxel_pixels", "far_view_max", "far_voxel_pixels", "far_detail_hold", "far_smooth", "far_view_debug_levels", "far_view_debug_mask", "ground_voxel_tint" };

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
	m_tiles(std::make_unique<Tiles>(Tiles::Opts{ /* atlas */ atlas, /* body */ body, /* horizon */ horizon, /* palette */ *m_palette,
		/* threads */ Tiles::threadsFor(0.5f), /* driver */ smgr->getVideoDriver(), /* budget */ nullptr, /* system */ "Far view", /* paint */ Tiles::Paint::Never, /* shared */ &shared,
		/* boxes */ true, /* grain */ m_grain.get(), /* near */ [this](const TileKey &k) { return near(k); }, /* forehand */ true })), // half the machine: the horizon is what a world is first seen by
	m_state(std::make_shared<DrawState>()),
	m_faces(Boxes::faces()),
	m_smooth_grid(Boxes::smooth())
{
	// one horizon a world: a second alive is a view kept past its WorldView (each holds a Tiles, up to a GB)
	if (++s_alive > 1)
		errorstream << "far: " << s_alive << " far views alive at once (body " << body << "): one wasn't let go" << std::endl;
	m_uniforms = make_irr<Uniforms>(m_state);
	u32 shader = ssrc->getShader("far_globe_shader", ShaderConstants{}, video::EMT_SOLID, m_uniforms.get());
	m_material.MaterialType = ssrc->getShaderInfo(shader).material;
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
	m_debug_mask = g_settings->getBool("far_view_debug_mask");
	m_state->tint = std::clamp(g_settings->getFloat("ground_voxel_tint"), 0.f, 10.f) / 100; // (as the near ground's: march/pass.cpp)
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

bool View::near(const TileKey &key) const
{
	const terragen::Atlas::Grid &g = m_grids.at(key.face);
	return m_mask->covers(key.face, g.low[0] + (int64_t)key.x * key.span(), g.low[1] + (int64_t)key.z * key.span(), key.span());
}

void View::OnRegisterSceneNode()
{
	if (IsVisible && m_showing)
		SceneManager->registerNodeForRendering(this, scene::ESNRP_SKY_BOX);
	ISceneNode::OnRegisterSceneNode();
}

void View::render()
{
	TF_ZONE("Far view render"); // Terraverse: inside Draw3D, timed (the debugger)
	gpu::Zone gpu("Far view");
	video::IVideoDriver *driver = SceneManager->getVideoDriver();
	scene::ICameraSceneNode *camera = SceneManager->getActiveCamera();
	if (!camera || SceneManager->getSceneNodeRenderPass() != scene::ESNRP_SKY_BOX)
		return;

	const v3f origin = camera->getAbsolutePosition() - m_eye * BS; // the scene position of map node (0, 0, 0)
	// The near world's columns as they are now, not at update(): the draw list
	// is made again after it (Game), and a frame behind, a block just drawn by
	// the near world was drawn by this too, its land a few blocks off over it,
	// and one just let go was drawn by neither, a hole.
	m_material.setTexture(0, nullptr); // (the material lets go of the mask's old textures before they go)
	m_material.setTexture(1, nullptr);
	// and of the last tile's shape (boxes()): a tile let go since (a new coarse planet lets go of many) took its
	// texture with it, and the frame's first setMaterial bound what was left, a crash (sprint 158)
	m_material.setTexture(2, nullptr);
	{
		TF_ZONE("Far view: mask");
		m_mask->update(m_map->coverage(), m_planted, (s16)std::floor((m_eye.Y + 0.5f) / MAP_BLOCKSIZE));
		m_open = edge::openFrom(m_map->coverage(), m_eye, m_cut);
	}
	// The camera's frustum as it draws this frame (its sides; the near and far
	// planes aren't the far view's). Not Camera::getFrustumCuller's, taken in
	// update(): the node's frustum is made as it renders, so that was the last
	// frame's, against this frame's camera offset. Flying, as the offset stepped,
	// it was a step off for a frame and culled tiles in plain sight: holes, the
	// neighbours' skirts standing round them.
	const scene::SViewFrustum &frustum = *camera->getViewFrustum();
	const auto culled = [&](const v3f &centre, f32 radius) {
		for (int p : { scene::SViewFrustum::VF_LEFT_PLANE, scene::SViewFrustum::VF_RIGHT_PLANE,
					 scene::SViewFrustum::VF_BOTTOM_PLANE, scene::SViewFrustum::VF_TOP_PLANE })
			if (frustum.planes[p].getDistanceTo(centre) > radius)
				return true;
		return false;
	};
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
	const video::ITexture *bound = nullptr;
	bool set = false;
	const auto masked = [&](const TileKey &key) {
		const Mask::Face *f = m_mask->face(key.face);
		m_state->mask = f ? 1 : 0;
		video::ITexture *texture = f ? f->texture : nullptr;
		if (f) {
			const terragen::Atlas::Grid &g = m_grids.at(key.face);
			// in double: grid positions are large, their differences small
			m_state->mask_shift[0] = (float)((double)g.low[0] + (double)key.x * key.span() + 0.5 - (double)f->i0);
			m_state->mask_shift[1] = (float)((double)g.low[1] + (double)key.z * key.span() + 0.5 - (double)f->j0);
			m_state->mask_size[0] = (float)f->width;
			m_state->mask_size[1] = (float)f->height;
			m_state->mask_base = f->base;
		}
		if (!set || texture != bound) {
			m_material.setTexture(0, texture);
			m_material.setTexture(1, f ? f->plants : nullptr);
			driver->setMaterial(m_material);
			bound = texture;
			set = true;
		}
	};
	// Each tile's place and whether it's in sight, found once a frame for the
	// passes below (each found them again: three times over every tile, most of
	// the far view's time drawing). `near`: how near its nearest point may be.
	struct Placed
	{
		const Tiles::Drawn *tile;
		core::matrix4 world;
		float near;
	};
	const auto placed = [&](const std::vector<Tiles::Drawn> &tiles) {
		std::vector<Placed> out;
		out.reserve(tiles.size());
		for (const Tiles::Drawn &tile : tiles) {
			const std::optional<core::matrix4> world = m_view->place(tile.middle);
			if (!world)
				continue;
			// a tile out of the camera's sight isn't drawn (in the scene, as the frustum is)
			// (its parts' boxes joined, then placed once: each part's placed was a share of the frame, every tile)
			aabb3f local(v3f(0));
			bool first = true;
			if (tile.boxes) {
				local = tile.boxes->box(); // its land's (its parts are only its plants)
				first = false;
			}
			for (const auto &part : tile.parts) {
				if (first)
					local = part->getBoundingBox();
				else
					local.addInternalBox(part->getBoundingBox());
				first = false;
			}
			aabb3f box(world->getTranslation());
			if (!first) {
				world->transformBoxEx(local);
				box.addInternalBox(local);
			}
			const float reach = box.getExtent().getLength() / 2;
			if (culled(box.getCenter(), reach))
				continue;
			out.push_back({ &tile, *world, box.getCenter().getDistanceFrom(camera->getAbsolutePosition()) - reach });
		}
		return out;
	};
	// `under`: the near world's ground, unmasked, for the cracks (only near it)
	const auto draw = [&](const std::vector<Placed> &tiles, bool under) {
		for (const Placed &p : tiles) {
			if (under && p.near > m_state->cut)
				continue;
			driver->setTransform(video::ETS_WORLD, p.world);
			masked(p.tile->key);
			if (under)
				m_state->mask = 0;
			m_state->level = m_debug_levels ? (float)p.tile->key.level : -1; // (the shader's told at each draw)
			if (p.tile->boxes)
				boxes(*p.tile, driver); // its land; its mesh is its plants
			for (const auto &part : p.tile->parts)
				driver->drawMeshBuffer(part.get());
			m_state->smooth = 0;
		}
	};
	const std::vector<Tiles::Drawn> behind_tiles = m_tiles->behind(), drawn_tiles = m_tiles->drawn();
	std::vector<Placed> behind, drawn;
	{
		TF_ZONE("Far view: place");
		behind = placed(behind_tiles);
		drawn = placed(drawn_tiles);
		// by face: the mask's texture changes once a face, not back and forth
		// (each a material set, dear on the CPU)
		const auto byFace = [](const Placed &a, const Placed &b) { return a.tile->key.face < b.tile->key.face; };
		std::stable_sort(behind.begin(), behind.end(), byFace);
		std::stable_sort(drawn.begin(), drawn.end(), byFace);
		trace::count("Far view: tiles [#]", (double)drawn_tiles.size(), trace::Fold::Sum);
		trace::count("Far view: tiles in sight [#]", (double)drawn.size(), trace::Fold::Sum);
		trace::count("Far view: stand-ins in sight [#]", (double)behind.size(), trace::Fold::Sum);
	}
	// First, in the camera's depth, the land under the near world, which
	// shows only through the cracks between its blocks' meshes; its depth
	// dropped after. Then the land, in its own depth (against the camera's
	// near plane, a tenth of a block, kilometres off a tile's walls behind its
	// ground came through), and in the same pass what fills its gaps: each
	// tile's skirts and the stand-ins, kept behind all land by the shader (the
	// depth's back slice: far_globe_shader). Once a backdrop pass of their
	// own, every tile drawn twice. The near world draws over it all, and only
	// where it has land.
	const core::matrix4 projection = driver->getTransform(video::ETS_PROJECTION);
	core::matrix4 own;
	own.buildProjectionMatrixPerspectiveFovLH(camera->getFOV(), camera->getAspectRatio(),
			std::max(m_open * edge::nearShare(camera) * BS, 0.1f * BS), std::max(camera->getFarValue(), m_reach));
	driver->setMaterial(m_material);
	{
		TF_ZONE("Far view: under");
		gpu::Zone gpu("Far view: under");
		m_state->under = 1;
		draw(drawn, true);
		m_state->under = 0;
	}
	driver->clearBuffers(video::ECBF_DEPTH);
	driver->setTransform(video::ETS_PROJECTION, own);
	{
		TF_ZONE("Far view: land");
		gpu::Zone gpu("Far view: land");
		draw(drawn, false); // first: the stand-ins behind are mostly hidden by it, early
		m_state->behind = 1;
		draw(behind, false);
		m_state->behind = 0;
	}
	m_state->mask = 0;
	driver->setTransform(video::ETS_PROJECTION, projection);
	driver->clearBuffers(video::ECBF_DEPTH);
}

void View::boxes(const Drawn &tile, video::IVideoDriver *driver)
{
	m_material.setTexture(2, tile.boxes->shape());
	m_material.setTexture(3, m_grain->texture());
	driver->setMaterial(m_material);
	m_state->boxes = 1;
	m_state->cell = (float)tile.key.cell();
	if (tile.hole) {
		// the hole in the stand-in's cells: its corner from the stand-in's, its span (doubles: a fine hole's
		// coordinates are large)
		const double cells = std::ldexp(1.0, tile.hole->level - tile.key.level) * TILE;
		const double x0 = tile.hole->x * cells - (double)tile.key.x * TILE, z0 = tile.hole->z * cells - (double)tile.key.z * TILE;
		m_state->hole[0] = (float)x0;
		m_state->hole[1] = (float)z0;
		m_state->hole[2] = (float)(x0 + cells);
		m_state->hole[3] = (float)(z0 + cells);
	}
	m_state->origin[0] = (float)(((s64)tile.key.x * TILE % 4096 + 4096) % 4096);
	m_state->origin[1] = (float)(((s64)tile.key.z * TILE % 4096 + 4096) % 4096);
	m_state->origin[2] = (float)tile.key.level;
	m_state->origin[3] = (float)tile.key.face;
	m_state->blocks[0] = tile.key.painted(0);
	m_state->blocks[1] = tile.key.painted(1);
	const auto run = [&](Boxes::Run r) {
		m_state->first = (float)r.first;
		driver->drawBuffers(m_faces->getVertexBuffer(), m_faces->getIndexBuffer(), r.count * 2);
	};
	// smooth past the finest level (its neighbour's the near world's ground), whole, and not a stand-in over a hole
	// (a hole's cells cut out one by one: only boxes have cells of their own)
	// (left set for its plants, drawn next: stood on its smooth ground, View::render's draw clears it)
	if (m_smooth && tile.key.level > 0 && !tile.hole && tile.boxes->whole()) {
		m_state->smooth = 1;
		driver->drawMeshBuffer(m_smooth_grid.get());
	} else if (!tile.hole)
		run(tile.boxes->all());
	else
		for (const Boxes::Run r : tile.boxes->under(m_state->hole))
			run(r);
	m_state->first = 0;
	m_state->boxes = 0;
	m_state->hole[0] = -1;
}

} // namespace far
