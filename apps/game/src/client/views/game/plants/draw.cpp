// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/draw.h"
#include "library/platform/trace/trace.h"
#include "src/client/render/gputime/gputime.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/util/math/numeric.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/settings/settings.h"
#include <ICameraSceneNode.h>
#include <SViewFrustum.h>
#include <IMeshBuffer.h>
#include <ISceneManager.h>
#include <IVideoDriver.h>
#include <algorithm>
#include <tuple>

namespace plants {

namespace {

bool outside(const scene::SViewFrustum &frustum, v3f middle, float radius);
// a frame's time making the next list of what's drawn, at most, from the frame's budget
constexpr u64 CHOOSE_EACH_FRAME_US = 1000;
const std::string CHOOSING = "choose plants";

} // namespace

void Draw::render(scene::ISceneManager *smgr, ClientMap &map, v3s16 offset, v3f camera, float range)
{
	TF_ZONE("Plants render");
	gpu::Zone gpu("Plants", gpu::Count::Pipeline);
	video::IVideoDriver *driver = smgr->getVideoDriver();
	const v3f eye = (camera - intToFloat(offset, 1)) * BS;
	scene::ICameraSceneNode *active = smgr->getActiveCamera();
	const scene::SViewFrustum *frustum = active ? active->getViewFrustum() : nullptr;
	const detail::Sight sight = detail::Sight::of((float)driver->getCurrentRenderTargetSize().Height,
			active ? active->getFOV() : 1.2f, o.voxel_pixels);
	m_whole_most = sight.reach(WHOLE_COARSEST);
	// Terraverse (sprint 136): chosen and culled on the GPU where the driver runs compute shaders
	if (frustum && gpuDraw(driver)) {
		const std::vector<v3s16> bent = o.touch.feet();
		m_gpu->draw({ /*found*/ o.found, /*map*/ map, /*offset*/ offset,
				/*eye*/ eye, /*range*/ range, /*whole_most*/ m_whole_most, /*sight*/ sight, /*frustum*/ *frustum,
				/*bent*/ bent });
		if (m_gpu->asks() != m_gpu_asks) {
			m_gpu_asks = m_gpu->asks();
			plant(m_gpu->waiting());
		}
		// (a plant being bent draws its own, moved by its springs)
		for (const v3s16 &foot : bent) {
			const Standing *p = o.found.at(foot);
			Bent *b = o.touch.at(foot);
			const std::optional<core::matrix4> world = p ? Found::worldOf(*p, map, offset) : std::nullopt;
			if (!b || !world)
				continue;
			driver->setTransform(video::ETS_WORLD, *world);
			video::SMaterial material = *o.catalogue.bent();
			material.ColorParam = p->light;
			// (both faces: pulled apart, its voxels show their insides, which were never meant to be seen)
			material.BackfaceCulling = false;
			material.FrontfaceCulling = false;
			b->draw(driver, material);
		}
		return;
	}
	{
		const Chose now{ o.found.generation(), o.catalogue.generation(), offset, eye, range,
			m_whole_most, std::chrono::steady_clock::now() };
		// a new list begun when this one's stale (and none's being made, or the plants it's made from changed); the
		// scene's origin moved, made at once (every place in the last one is off)
		const bool moved = now.offset != m_chose.offset;
		if ((!m_choosing.on && stale(now)) || moved || (m_choosing.on && m_choosing.key.found != now.found)) {
			m_choosing = Choosing{};
			m_choosing.on = true;
			m_choosing.key = now;
			m_choosing.sight = sight;
		}
		if (m_choosing.on) {
			TF_ZONE("Plants: choose");
			if (choose(map, moved)) {
				m_chosen = std::move(m_choosing.chosen);
				m_chose = m_choosing.key;
				plant(m_choosing.waiting);
				m_choosing = Choosing{};
			}
		}
	}
	// each frame: only what's in view, and the bent drawn from their own
	std::vector<One> &draws = m_draws; // (kept between frames, its room with it: thousands a frame)
	draws.clear();
	double vertices[2] = { 0, 0 };
	const bool bending = o.touch.any();
	for (const Chosen &c : m_chosen) {
		if (frustum && outside(*frustum, c.middle, c.radius))
			continue;
		// (a plant being bent draws its own, moved by its springs)
		if (Bent *bent = bending ? o.touch.at(c.foot) : nullptr) {
			driver->setTransform(video::ETS_WORLD, c.one.world);
			video::SMaterial material = *o.catalogue.bent(); // (only bent where there's one: Touch)
			material.ColorParam = c.one.light;
			material.BackfaceCulling = false; // (both faces, as above)
			material.FrontfaceCulling = false;
			bent->draw(driver, material);
			continue;
		}
		draws.push_back(c.one);
		vertices[c.kind] += c.vertices;
	}
	const Drawn drawn = o.catalogue.instanced() ? instanced(driver, draws) : oneByOne(driver, draws);
	trace::count("Plants: drawn [#]", (double)draws.size(), trace::Fold::Last);
	trace::count("Plants: vertices drawn [#]", drawn.vertices, trace::Fold::Last);
	trace::count("Plants: draw calls [#]", drawn.calls, trace::Fold::Last);
	trace::count("Plants: crowns' vertices [#]", vertices[0], trace::Fold::Last);
	trace::count("Plants: small plants' vertices [#]", vertices[1], trace::Fold::Last);
	// past what a mid GPU draws in a few ms: said in the debugger, never drawn coarser for it (the LOD setting,
	// voxel_pixels, is the player's say in how much is drawn; plants are always the ground's detail)
	trace::count("Plants: crowns over budget [#]", vertices[0] > BUDGETS[0] ? 1 : 0, trace::Fold::Sum);
	trace::count("Plants: small plants over budget [#]", vertices[1] > BUDGETS[1] ? 1 : 0, trace::Fold::Sum);
}

// The GPU's chooser, made the first time it's asked for where the driver can (none if it can't, or its shader
// won't build: said so, and plants are chosen on the CPU as before)
GpuDraw *Draw::gpuDraw(video::IVideoDriver *driver)
{
	if (m_gpu || m_gpu_failed)
		return m_gpu.get();
	m_gpu_failed = true;
	if (!g_settings->getBool("plants_gpu") || !driver->queryFeature(video::EVDF_NEAR_ARENA) || !o.catalogue.instanced() ||
			!o.catalogue.bent())
		return nullptr;
	try {
		m_gpu = std::make_unique<GpuDraw>(GpuDraw::Opts{ /*driver*/ driver, /*catalogue*/ o.catalogue });
		m_gpu_failed = false;
	} catch (const std::exception &e) {
		errorstream << "plants: chosen on the CPU, the GPU's chooser couldn't be made: " << e.what() << std::endl;
	}
	return m_gpu.get();
}

// Whether what was chosen is out of date: the scene's origin moved; or, a tenth of a second on at least, other plants
// found, meshes made or let go, the eye two nodes on, or a second gone.
bool Draw::stale(const Chose &now) const
{
	const Chose &was = m_chose;
	if (now.offset != was.offset)
		return true; // (every plant's place moved with the scene's origin: at once)
	// at most ten times a second: as the map streams in, plants are found and meshes made most frames
	if (now.at - was.at < std::chrono::milliseconds(100))
		return false;
	if (now.found != was.found || now.made != was.made || now.range != was.range || now.whole_most != was.whole_most)
		return true;
	if (now.eye.getDistanceFromSQ(was.eye) > 4 * BS * BS || now.at - was.at > std::chrono::seconds(1))
		return true;
	return false;
}

// Each plant in range: where it stands, the mesh its distance picks, the ball round it; sorted as they're drawn.
// A share a frame (`whole`: all of it now): whether the list's done.
bool Draw::choose(ClientMap &map, bool whole)
{
	Choosing &c = m_choosing;
	const std::vector<Standing> &all = o.found.all();
	frame::Slice slice = o.budget.slice(CHOOSING, CHOOSE_EACH_FRAME_US);
	const v3s16 offset = c.key.offset;
	const v3f eye = c.key.eye;
	const float range = c.key.range;
	for (; c.next < all.size(); c.next++) {
		if (!whole && (c.next & 63) == 63 && !slice.more()) {
			slice.left(all.size() - c.next);
			return false;
		}
		const Standing &p = all[c.next];
		// (plants come a block at a time: its transform found once for them all)
		if (p.block != c.last) {
			c.last = p.block;
			c.block = Found::blockWorld(p.block, map, offset);
		}
		if (!c.block)
			continue;
		const core::matrix4 world = *c.block * p.local;
		v3f foot(0, 0, 0);
		world.transformVect(foot);
		const float away = (foot - eye).getLength() / BS;
		if (away > std::min(p.sprig.crown() ? 1e9f : m_whole_most, range + MAP_BLOCKSIZE))
			continue;
		const int kind = p.sprig.crown() ? 0 : 1;
		// (the ground's grain where it stands: the same LOD, voxel_pixels)
		const s32 grain = grainOf(c.sight, away);
		scene::IMesh *mesh = o.catalogue.get(p.sprig.forest, p.sprig.id, kind == 0 ? Catalogue::Kind::Crown : Catalogue::Kind::Whole,
				grain, away, p.picked);
		if (!mesh) {
			c.waiting.insert(p.block);
			continue;
		}
		v3f middle = mesh->getBoundingBox().getCenter();
		world.transformVect(middle);
		double vertices = 0;
		for (u32 k = 0; k < mesh->getMeshBufferCount(); k++)
			vertices += mesh->getMeshBuffer(k)->getVertexCount();
		c.chosen.push_back({ { mesh, world, p.light, p.sprig.mirror() }, grab(mesh), p.foot, middle,
			mesh->getBoundingBox().getExtent().getLength() * 0.5f * BS, kind, vertices });
	}
	std::sort(c.chosen.begin(), c.chosen.end(), [](const Chosen &a, const Chosen &b) {
		return std::tie(a.one.mesh, a.one.mirror, a.one.light.color) < std::tie(b.one.mesh, b.one.mirror, b.one.light.color);
	});
	return true;
}

// The columns whose blocks' plants are all worked out, but for those with one waiting for its mesh
void Draw::plant(const std::unordered_set<v3s16> &waiting)
{
	std::unordered_set<v2s16> columns, unready;
	for (const v3s16 &b : waiting)
		unready.insert(v2s16(b.X, b.Z));
	for (const v3s16 &b : o.found.left())
		unready.insert(v2s16(b.X, b.Z));
	for (const v3s16 &b : o.found.done())
		if (!unready.count(v2s16(b.X, b.Z)))
			columns.insert(v2s16(b.X, b.Z));
	if (columns != m_planted) {
		m_planted = std::move(columns);
		m_planted_generation++;
	}
}

// Each mesh (and winding) in one call per buffer, every plant drawn from it an instance.
Draw::Drawn Draw::instanced(video::IVideoDriver *driver, const std::vector<One> &draws)
{
	Drawn out;
	driver->setTransform(video::ETS_WORLD, core::matrix4());
	video::SMaterial material = *o.catalogue.instanced();
	// every instance of the frame, uploaded once; each run of one mesh (and winding) drawn from its stretch of them
	std::vector<video::IVideoDriver::SInstance> &instances = m_instances; // (kept between frames, as draws)
	instances.resize(draws.size());
	for (size_t k = 0; k < draws.size(); k++) {
		std::copy(draws[k].world.pointer(), draws[k].world.pointer() + 16, instances[k].world);
		instances[k].light = draws[k].light;
	}
	if (instances.empty())
		return out;
	driver->setInstances(instances.data(), (u32)instances.size());
	// each run of a mesh in the near arena gathered by winding, all of a winding's drawn in one call (drawNear); the
	// rest a call a buffer
	std::vector<video::IVideoDriver::SNearRun> near[2];
	for (size_t from = 0; from < draws.size();) {
		const One &first = draws[from];
		size_t to = from;
		while (to < draws.size() && draws[to].mesh == first.mesh && draws[to].mirror == first.mirror)
			to++;
		for (u32 k = 0; k < first.mesh->getMeshBufferCount(); k++)
			out.vertices += (double)first.mesh->getMeshBuffer(k)->getVertexCount() * (to - from);
		if (const NearHeld *held = o.catalogue.near(first.mesh)) {
			for (const video::IVideoDriver::SNearRange &r : held->ranges())
				near[first.mirror].push_back({ r, (u32)from, (u32)(to - from) });
			from = to;
			continue;
		}
		// (mirrored, its faces wind the other way)
		material.BackfaceCulling = !first.mirror;
		material.FrontfaceCulling = first.mirror;
		driver->setMaterial(material);
		for (u32 k = 0; k < first.mesh->getMeshBufferCount(); k++) {
			driver->drawInstanced(first.mesh->getMeshBuffer(k), (u32)from, (u32)(to - from));
			out.calls++;
		}
		from = to;
	}
	for (int mirror = 0; mirror < 2; mirror++) {
		if (near[mirror].empty())
			continue;
		material.BackfaceCulling = !mirror;
		material.FrontfaceCulling = mirror;
		driver->setMaterial(material);
		driver->setTransform(video::ETS_WORLD, core::matrix4());
		driver->drawNear(near[mirror].data(), (u32)near[mirror].size(), instances.data(), (u32)instances.size());
		out.calls++;
	}
	return out;
}

// Each plant its own call (a driver that can't draw instances): grouped by mesh and light, so the material's set
// again only when the light or the winding changes.
Draw::Drawn Draw::oneByOne(video::IVideoDriver *driver, const std::vector<One> &draws)
{
	Drawn out;
	video::SMaterial material = o.catalogue.material();
	bool set = false;
	for (const One &d : draws) {
		if (!set || d.light != material.ColorParam || d.mirror != material.FrontfaceCulling) {
			material.ColorParam = d.light;
			material.BackfaceCulling = !d.mirror;
			material.FrontfaceCulling = d.mirror;
			driver->setMaterial(material);
			set = true;
		}
		driver->setTransform(video::ETS_WORLD, d.world);
		for (u32 k = 0; k < d.mesh->getMeshBufferCount(); k++) {
			driver->drawMeshBuffer(d.mesh->getMeshBuffer(k));
			out.vertices += d.mesh->getMeshBuffer(k)->getVertexCount();
			out.calls++;
		}
	}
	return out;
}

// The voxels to a block a plant `away` nodes off is drawn at: the ground's there (a voxel `pixels` on screen), from
// sixteenths to whole blocks.
s32 Draw::grainOf(const detail::Sight &sight, float away)
{
	// (no finer than quarters, 2026-12-22: as a tree's wood is laid, make/place/terra_flora.cpp's WOOD_GRAIN)
	const int exponent = std::clamp(sight.exponent(away), -2, 0);
	return 1 << -exponent;
}

namespace {

// A ball wholly on the far side of one of the frustum's planes (their normals point out of it).
bool outside(const scene::SViewFrustum &frustum, v3f middle, float radius)
{
	for (int k = 0; k < scene::SViewFrustum::VF_PLANE_COUNT; k++)
		if (frustum.planes[k].getDistanceTo(middle) > radius)
			return true;
	return false;
}

} // namespace

} // namespace plants
