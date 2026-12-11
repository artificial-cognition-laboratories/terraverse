// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/base/irr_v3d.h"
#include "src/client/views/game/plants/gpu_buffer.h"
#include <SMaterial.h>
#include <array>
#include <optional>
#include <plane3d.h>
#include <vector>

namespace plants {

/*
	One look at the plants, chosen on the GPU (plants_cull, sprint 160: out of
	GpuDraw, which has two, the eye's and the sun's): which plants it sees, at
	what detail, laid out as indirect draw commands and their instances in its
	own buffers. The plants, where their blocks are and their species' meshes
	are GpuDraw's, shared by both.
*/
class Cull
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
		u32 program; // plants_cull, GpuDraw's
	};
	explicit Cull(Opts o);
	~Cull();
	Cull(const Cull &) = delete;
	Cull &operator=(const Cull &) = delete;

	// What both looks read: GpuDraw's buffers and how much is in them
	struct Shared
	{
		u32 plants, blocks, species, meshes, hidden, wanted; // buffers
		u32 count;  // plant slots
		u32 hidden_count;
		u32 kinds;  // species
		size_t room; // instances it may lay out (each plant's mesh's buffers' worth)
	};
	// How it looks
	struct Look
	{
		v3f eye;          // in the scene, BS: details are picked by distance from it
		float whole_most; // how far small plants are, nodes
		float pixels;     // the sight's pixels over its scale (detail::Sight)
		float range;      // how far crowns are, nodes
		std::optional<std::array<core::plane3df, 6>> planes; // the view's (none: all round, out to range)
		bool asking;      // whether what's wanted is written (the eye's, a few times a second)
		int least;        // the finest detail drawn (0: 16 voxels a node, 2: 4)
		float budget;     // the crowns' indices, past which they're drawn coarser
	};

	// The meshes' draw commands, as GpuDraw's table lays them out (five a buffer; one winding's)
	void table(const std::vector<u32> &commands);
	// The plants chosen and laid out for this look
	void run(const Shared &shared, const Look &look);
	// What's laid out, drawn: each winding in one call, the material's culling as it is for a plant drawn as made (a
	// mirrored one's the other side)
	void draw(video::SMaterial material);
	bool empty() const { return m_command_count == 0; }

private:
	Opts o;
	GpuBuffer m_commands, m_counts, m_chosen, m_instances;
	u32 m_load = 0; // the crowns' cost and how much coarser they're drawn (the shader's; never read back)
	u32 m_command_count = 0;
};

} // namespace plants
