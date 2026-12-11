// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/render/map/detail/sight.h"
#include "src/client/views/game/plants/catalogue.h"
#include "src/client/views/game/plants/found.h"
#include "src/client/views/game/plants/gpu_draw.h"
#include "src/client/views/game/plants/touch.h"
#include "src/client/world/frame/budget.h"
#include "irr_ptr.h"
#include <IMesh.h>
#include <chrono>
#include <unordered_set>

namespace scene { class ISceneManager; class IMesh; }
namespace video { class IVideoDriver; }

namespace plants {

/*
	Drawing the plants in view: each at the detail its distance picks, from
	its shared mesh (or its own, if it's being bent), none out of view; every
	plant of one mesh an instance of one draw where the driver can.
	How fine is the ground's rule (detail::Sight): its voxels as fine as keeps
	them `voxel_pixels` on screen, sixteenths of a block down to whole blocks,
	the same size for every plant, and for the ground beside it.
*/
class Draw
{
public:
	// The map block columns (x, z) whose plants are all drawn: worked out and none waiting for its mesh. The far
	// view's plants give way only there (they went where the near world's ground was, and its trees came after: a
	// moment of none). Changes when `generation` does.
	struct Planted
	{
		const std::unordered_set<v2s16> &columns;
		u64 generation;
	};
	Planted planted() const { return { m_planted, m_planted_generation }; }

	// How far a small plant's drawn (nodes; a crown, as far as the map is): till its voxels would be WHOLE_COARSEST
	// to a block, by the last frame's sight
	float wholeMost() const { return m_whole_most; }

	struct Opts
	{
		Catalogue &catalogue;
		Found &found;
		Touch &touch;
		float voxel_pixels; // a voxel's never drawn smaller than this on screen: how fine a plant is, as the ground's
		frame::Budget &budget; // choosing what's drawn takes its share of the frame
	};
	explicit Draw(Opts o) : o(o) {}

	// The plants in view, the scene's origin at `offset` (nodes), the camera at `camera` (nodes), the map drawn out to
	// `range` (nodes).
	void render(scene::ISceneManager *smgr, ClientMap &map, v3s16 offset, v3f camera, float range);
	// Into the sun's shadow map, as last drawn (sprint 160; drawn on the CPU, none cast: its fallback's for drivers
	// with no compute)
	void cast(const GpuDraw::Cast &c)
	{
		if (m_gpu)
			m_gpu->cast(c);
	}
	// What the last cast chose, drawn again by `type` (the canopy's, from above: sprint 162)
	void again(video::E_MATERIAL_TYPE type)
	{
		if (m_gpu)
			m_gpu->again(type);
	}

private:
	// A plant drawn from a shared mesh: where, lit how, mirrored or not
	struct One
	{
		scene::IMesh *mesh;
		core::matrix4 world;
		video::SColor light;
		bool mirror;
	};
	// A plant as chosen: its mesh at the detail its distance picks, where, and the ball round it (for the frustum)
	struct Chosen
	{
		One one;
		// (held: the catalogue may let it go while this is kept, up to a tenth of a second)
		irr_ptr<scene::IMesh> mesh;
		v3s16 foot;
		v3f middle;
		float radius;
		int kind; // 0 a crown, 1 a small plant (BUDGETS)
		double vertices;
	};
	std::unique_ptr<GpuDraw> m_gpu; // Terraverse: chosen on the GPU (sprint 136), where it can be
	bool m_gpu_failed = false;
	u64 m_gpu_asks = ~0ull;
	GpuDraw *gpuDraw(video::IVideoDriver *driver);
	std::vector<One> m_draws;                                // this frame's (Draw::render)
	std::vector<video::IVideoDriver::SInstance> m_instances; // and their instances
	// What the chosen were chosen for: worked out again only when it changes. Every plant every frame (where it
	// stands, its distance, its detail, its mesh, the sort) was 4 ms of the main thread with the GPU done in 1.
	struct Chose
	{
		u64 found = ~0ull, made = ~0ull;
		v3s16 offset;
		v3f eye;
		float range = 0, whole_most = 0;
		// and once a second whatever: choosing is what tells the catalogue a mesh is still used (unasked, it's let go)
		std::chrono::steady_clock::time_point at;
	};
	struct Drawn
	{
		double vertices = 0, calls = 0;
	};
	// What each kind of plant (Catalogue::Kind: crowns, small plants) should draw a frame, in vertices: past it, the
	// debugger says so (it once drew them coarser, down to 0.3 of the ground's distances: plants coarser than the sand
	// they stood on). 4.6 M between them held the GPU ~7 ms a frame (sprint 131's reports); a mid GPU draws ~2.5 M in a few.
	static constexpr double BUDGETS[2] = { 1'500'000, 1'000'000 };
	static constexpr int WHOLE_COARSEST = 0; // whole blocks: as far as the near world (the far view goes on from there)
	float m_whole_most = 48;
	static s32 grainOf(const detail::Sight &sight, float away);
	Opts o;
	std::vector<Chosen> m_chosen; // sorted by mesh, winding and light: the order they're drawn in
	std::unordered_set<v2s16> m_planted;
	u64 m_planted_generation = 0;
	void plant(const std::unordered_set<v3s16> &waiting);
	Chose m_chose;
	bool stale(const Chose &now) const;
	// The next list, made a little a frame (all at once, it was 6–8 ms the frames it ran): the last drawn meanwhile.
	// Started as of `key`; carried on till the budget's spent, or to the end when `whole`; whether it's done.
	struct Choosing
	{
		bool on = false;
		Chose key;
		detail::Sight sight;
		size_t next = 0;               // the plant of Found::all() it's up to
		v3s16 last{ S16_MIN, S16_MIN, S16_MIN };
		std::optional<core::matrix4> block; // its block's transform (plants come a block at a time)
		std::vector<Chosen> chosen;
		std::unordered_set<v3s16> waiting; // blocks with a plant whose mesh isn't made yet
	} m_choosing;
	bool choose(ClientMap &map, bool whole);
	Drawn instanced(video::IVideoDriver *driver, const std::vector<One> &draws);
	Drawn oneByOne(video::IVideoDriver *driver, const std::vector<One> &draws);
};

} // namespace plants
