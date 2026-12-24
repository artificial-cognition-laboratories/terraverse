// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/sim/water/liquids.h"
#include "src/client/render/gputime/gputime.h"
#include "src/client/render/shaders/shader.h"
#include "library/platform/trace/trace.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/system/profiler.h"
#include <ISceneManager.h>
#include <IVideoDriver.h>
#include <algorithm>
#include <cmath>

namespace liquids {

namespace {
video::SMaterial flatMaterial();
video::SMaterial litMaterial(IShaderSource *shaders, const video::SMaterial &from);
bool runsOnGpu(scene::ISceneManager *smgr);
Grid::Opts fineGrid();
} // namespace

Layer::Layer(Opts o) :
	scene::ISceneNode(o.smgr->getRootSceneNode(), o.smgr, -1),
	m_material(flatMaterial()),
	m_water(litMaterial(o.shaders, m_material)),
	m_gpu(runsOnGpu(o.smgr)),
	m_grid(fineGrid()),
	m_flat({ /*ndef*/ *o.ndef, /*grid*/ m_grid, /*budget*/ o.budget }),
	m_scan({ /*ndef*/ *o.ndef, /*grid*/ m_grid }),
	m_base({ /*grid*/ m_grid }),
	m_flow({ /*grid*/ m_grid }),
	m_drops({ /*ndef*/ *o.ndef, /*grid*/ m_grid, /*grid_runs*/ m_gpu }),
	m_draw(m_gpu ? std::make_unique<Draw>(Draw::Opts{ /*smgr*/ o.smgr, /*shaders*/ o.shaders, /*ndef*/ *o.ndef,
			/*grid*/ m_grid, /*material*/ m_material, /*look*/ m_look }) : nullptr),
	m_inspect({ /*grid*/ m_grid, /*look*/ m_look, /*base*/ m_base, /*flat*/ m_flat })
{}

void Layer::update(const std::unordered_set<v3s16> &changed, const std::unordered_set<v3s16> &ground,
		const std::vector<Stream> &streams, const std::vector<Mover> &movers, const HeldWater &held, ClientMap &map,
		v3s16 offset, v3f camera, std::optional<s16> sea, u32 daynight, float dtime, bool hurrying)
{
	m_offset = offset;
	// what the water's thread did since the last frame, collected while it's idle; then the map's part of the water
	// (here: the map's the main thread's), then the grid's own work handed to its thread, run while the frame's drawn.
	// Still busy (placing the grid ran to 16 ms): never waited for (sprint 133), the water a frame behind, what changed
	// meanwhile kept for the next
	if (!m_runner.idle()) {
		m_held_changed.insert(changed.begin(), changed.end());
		m_held_ground.insert(ground.begin(), ground.end());
		trace::count("Water: frames behind [#]", 1, trace::Fold::Sum);
		return;
	}
	m_runner.wait(); // (idle: rethrows what it threw)
	std::optional<trace::Zone> letting;
	static const u32 LETTING_ZONE = trace::intern("Water: thread's taken in");
	letting.emplace(LETTING_ZONE);
	m_flat.letGo(m_done.let_go);
	m_done.let_go.clear();
	m_flat.letGo(m_done.scanned.let_go);
	m_flat.taken(m_done.scanned.taken);
	m_done.scanned = {};
	m_ask.reset(); // (its blocks let go of here, on the main thread)
	letting.reset();
	if (m_draw)
		m_draw->collect(map);

	// (the debugger can have rivers drawn at the level they were generated at)
	static const Rivers unrisen;
	const HeldWater shown = m_look.rise ? held : HeldWater{ &unrisen, held.surface, nullptr };
	m_inspect.frame(riseAt(*held.rivers, v3s16(std::lround(camera.X), std::lround(camera.Y), std::lround(camera.Z))));
	const Frame frame{ offset, camera, sea, shown, daynight };
	std::unordered_set<v3s16> all_changed = std::move(m_held_changed), all_ground = std::move(m_held_ground);
	m_held_changed.clear();
	m_held_ground.clear();
	all_changed.insert(changed.begin(), changed.end());
	all_ground.insert(ground.begin(), ground.end());
	{
		TF_ZONE("Water: flat, begun");
		m_flat.begin(all_changed, all_ground, map, shown, camera, dtime);
	}

	std::unordered_set<v3s16> blocks(all_changed);
	blocks.insert(all_ground.begin(), all_ground.end());
	// Flown past too fast to see it slosh: the grid waits, and what's new is drawn flat
	const bool grid_runs = m_gpu && !hurrying;
	if (grid_runs) {
		TF_ZONE("Water: scan, asked");
		m_ask = m_scan.ask(blocks, all_changed, map, shown);
		m_drops.pour(streams);
	}
	{
		TF_ZONE("Water: drops fall");
		m_drops.fall(map, dtime);
	}
	{
		TF_ZONE("Water: flat");
		g_profiler->graphAdd("Water flat blocks", m_flat.rebuild(map, hurrying));
	}
	{
		TF_ZONE("Water: drops");
		m_drops.build(map, offset, daynight);
	}
	if (grid_runs)
		m_runner.start([this, frame, dtime, movers] { run(frame, dtime, movers); });
}

// The grid's own work, on the water's thread: following the camera, easing to the server's levels, the shallow
// water, the texels. Nothing of the map's: what it lets go of is drawn flat at the next frame (m_done).
void Layer::run(const Frame &frame, float dtime, const std::vector<Mover> &movers)
{
	TF_ZONE("Water thread");
	const v3f camera = frame.camera;
	// the tiles asked looked at first, as the grid stood when they were chosen
	if (m_ask) {
		TF_ZONE("Water thread: scan");
		m_done.scanned = m_scan.look(*m_ask, frame, micros());
		m_ask->region->shed(); // (only its blocks left for the main thread)
	}
	{
		TF_ZONE("Water thread: place");
		Grid::Placed placed = m_grid.place(camera);
		m_done.let_go = std::move(placed.let_go);
		if (placed.moved)
			m_draw->moved();
	}
	{
		TF_ZONE("Water thread: run");
		m_base.retarget();
		// (frozen by the debugger: held where it is, to be looked at)
		if (!m_look.frozen) {
			m_base.ease(dtime);
			m_flow.push(movers, dtime);
			const float dt = m_flow.dt();
			m_owed = std::min(m_owed + dtime, dt * m_flow.mostSteps());
			for (; m_owed >= dt; m_owed -= dt)
				m_flow.step(dt, camera);
		}
	}
	m_draw->texels();
}

Inspect &Layer::inspect()
{
	// (its controls change the grid: never while the water's thread has it)
	m_runner.wait();
	return m_inspect;
}

void Layer::OnRegisterSceneNode()
{
	if (IsVisible)
		SceneManager->registerNodeForRendering(this, scene::ESNRP_TRANSPARENT);
	ISceneNode::OnRegisterSceneNode();
}

void Layer::render()
{
	TF_ZONE("Water render"); // Terraverse: inside Draw3D, timed (the debugger)
	gpu::Zone gpu("Water", gpu::Count::Pipeline);
	video::IVideoDriver *driver = SceneManager->getVideoDriver();
	if (SceneManager->getSceneNodeRenderPass() != scene::ESNRP_TRANSPARENT)
		return;
	driver->setMaterial(m_water);
	if (m_look.flat)
		m_flat.render(driver, m_offset);
	if (m_draw && m_look.grid) {
		m_draw->render(driver, m_offset);
		driver->setMaterial(m_material);
	}
	m_drops.render(driver);
}

namespace {

video::SMaterial flatMaterial()
{
	video::SMaterial m;
	m.MaterialType = video::EMT_TRANSPARENT_VERTEX_ALPHA;
	m.BackfaceCulling = false;
	m.ZWriteEnable = video::EZW_OFF;
	m.FogEnable = true;
	return m;
}

// The flat water lit as the grid's is (water.glsl): what it mirrors and glints added over what's under it, how much
// of that shows its depth's (blended premultiplied)
video::SMaterial litMaterial(IShaderSource *shaders, const video::SMaterial &from)
{
	video::SMaterial m = from;
	const u32 shader = shaders->getShader("liquid_flat_shader", ShaderConstants{}, video::EMT_ONETEXTURE_BLEND);
	m.MaterialType = shaders->getShaderInfo(shader).material;
	m.MaterialTypeParam = video::pack_textureBlendFunc(video::EBF_ONE, video::EBF_ONE_MINUS_SRC_ALPHA);
	m.FogEnable = false; // (the shader fogs)
	return m;
}

// The grid's drawn on the GPU where the driver reads a texture in a vertex shader (GL 3)
bool runsOnGpu(scene::ISceneManager *smgr)
{
	if (smgr->getVideoDriver()->getDriverType() != video::EDT_OPENGL3) {
		warningstream << "liquids: water near is run and drawn on OpenGL 3 only; here it's drawn flat" << std::endl;
		return false;
	}
	return g_settings->getBool("water_fine");
}

// A sixteenth, as far as the setting reaches each way (read once: the grid's
// texture is this size for as long as the world's open)
Grid::Opts fineGrid()
{
	const int nodes = int(std::lround(g_settings->getFloat("water_fine_reach") * 2));
	return { /*res*/ 16, /*nodes*/ nodes, /*follow*/ 4, /*scans*/ 24 };
}

} // namespace

} // namespace liquids
