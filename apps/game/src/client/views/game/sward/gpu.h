// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/sward/source.h"
#include "src/client/views/game/plants/gpu_buffer.h"
#include "src/client/views/game/sward/fields.h"
#include "src/engine/platform/util/data/spans.h"
#include <array>
#include <chrono>
#include <unordered_map>
#include <vector>

class ClientMap;
namespace scene { struct SViewFrustum; }

namespace sward {

/*
	The grass drawn (sprint 170): every tuft in reach kept on the GPU (a
	block's written only when its tufts change), and each frame a compute
	shader (sward_cull) culls them by the view, picks each one's detail and
	whether it's drawn at all by how far off it is, and lays out the
	instances and draw commands, drawn in one call. Its meshes are its
	source's (the grass's from the plant catalogue, the small plants' from
	their sprites: 2026-12-23), asked for a few times a second so they're kept.
	One for each kind Fields lays.
*/
// The rings (nodes): every tuft at its finest to near, thinning and coarser to middle, thinner to reach
struct Rings
{
	float near = 16, middle = 40, reach = 64;
};

class Gpu
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
		Source &source;
		video::SMaterial material; // what tufts are drawn with: instanced, swaying
		Fields::Kind kind;         // which of what Fields lays
		Rings rings;
		const char *name;          // in the debugger's counters ("Grass", "Herbs")
	};
	explicit Gpu(Opts o);
	~Gpu();
	Gpu(const Gpu &) = delete;
	Gpu &operator=(const Gpu &) = delete;


	struct Frame
	{
		const Fields &fields;
		ClientMap &map;
		v3s16 offset; // the scene's origin, nodes
		v3f eye;      // in the scene, BS
		const scene::SViewFrustum &frustum;
	};
	void draw(const Frame &f);
	video::SMaterial &material() { return o.material; }

private:
	struct Slot;
	struct Species;
	struct Held
	{
		u32 first, count; // its span of slots
		u32 slot;         // its block slot
		u64 changed;
	};
	void upload(const Fields &fields);
	void hold(v3s16 bp, const std::vector<Tuft> &tufts, u64 changed);
	void release(v3s16 bp);
	void place(const Frame &f);
	bool ask(const Frame &f);
	void table();

	Opts o;
	u32 m_program = 0;
	plants::GpuBuffer m_tufts, m_blocks, m_species, m_meshes, m_commands, m_counts, m_chosen, m_instances;
	u64 m_fields = ~0ull;
	std::vector<Slot> m_slots;
	size_t m_dirty_from = 0, m_dirty_to = 0; // the slots to write again, [from, to)
	Spans m_spans;
	std::unordered_map<v3s16, Held> m_held;
	std::vector<v3s16> m_blocks_at; // each block slot's
	std::vector<u32> m_free_blocks;
	// the grasses: each (forest, id) once, its meshes at each detail as last looked up
	std::unordered_map<u64, u32> m_species_of;
	std::vector<std::pair<u32, u32>> m_species_key;
	std::vector<float> m_species_away; // each's nearest block, as last asked (nodes)
	std::vector<std::array<scene::IMesh *, 3>> m_species_mesh;
	u64 m_source = ~0ull;
	size_t m_tabled = ~(size_t)0; // the species the table was made for
	u32 m_command_count = 0;
	std::chrono::steady_clock::time_point m_asked{};
};

} // namespace sward
