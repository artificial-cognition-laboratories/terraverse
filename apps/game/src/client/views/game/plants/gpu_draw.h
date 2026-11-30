// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/render/map/detail/sight.h"
#include "src/client/views/game/plants/catalogue.h"
#include "src/client/views/game/plants/standing.h"
#include <chrono>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class ClientMap;
namespace scene { struct SViewFrustum; }
namespace video { class IVideoDriver; }

namespace plants {

/*
	The plants in view chosen on the GPU (sprint 136): every plant found kept
	there (written again only when what's found changes), and each frame a
	compute shader (plants_cull) culls them by the view, picks each one's
	detail by the ground's rule and writes the instances and the draw
	commands; drawn in two calls, one a winding. The CPU says only where each
	block is drawn this frame, and, a few times a second, which plant meshes
	each block's distance needs (asked of the Catalogue, the nearest made
	drawn meanwhile). A plant being bent is left out (Touch draws it).
*/
class GpuDraw
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
		Catalogue &catalogue;
	};
	explicit GpuDraw(Opts o);
	~GpuDraw();
	GpuDraw(const GpuDraw &) = delete;
	GpuDraw &operator=(const GpuDraw &) = delete;

	struct Frame
	{
		const std::vector<Standing> &standing; // every plant found (Found::all)
		u64 found;                             // its generation
		ClientMap &map;
		v3s16 offset;     // the scene's origin, nodes
		v3f eye;          // in the scene, BS
		float range;      // how far crowns are drawn, nodes
		float whole_most; // how far small plants are, nodes
		detail::Sight sight;
		const scene::SViewFrustum &frustum;
		const std::vector<v3s16> &bent; // the feet of those drawn by Touch
	};
	void draw(const Frame &f);
	// The blocks with a plant no mesh is made for yet (the far view's plants stay there meanwhile)
	const std::unordered_set<v3s16> &waiting() const { return m_waiting; }
	// The plant standing at a foot (a bent one's, to draw it), none if none's found there
	const Standing *at(v3s16 foot) const;
	// Changes each time the meshes are asked for again (waiting() with them)
	u64 asks() const { return m_asks; }

private:
	struct Plant;
	struct Species;
	void upload(const Frame &f);
	void ask(const Frame &f, const std::vector<core::matrix4> &worlds);
	void resolve();
	void table();
	void ensure(u32 &buffer, size_t &have, size_t bytes);

	Opts o;
	u32 m_program = 0;
	// the GPU's buffers, and how long each is (bytes)
	u32 m_plants = 0, m_blocks = 0, m_species = 0, m_meshes = 0, m_commands = 0, m_counts = 0, m_chosen = 0,
		m_instances = 0, m_hidden = 0;
	size_t m_plants_n = 0, m_blocks_n = 0, m_species_n = 0, m_meshes_n = 0, m_commands_n = 0, m_counts_n = 0,
		m_chosen_n = 0, m_instances_n = 0, m_hidden_n = 0;
	// what's found, as uploaded
	u64 m_found = ~0ull;
	const std::vector<Standing> *m_standing = nullptr;
	u32 m_count = 0;                                    // plants
	std::vector<v3s16> m_blocks_at;                     // each block slot's
	std::unordered_map<v3s16, u32> m_block_of;          // and each block's slot
	using Key = std::tuple<u32, u32, Catalogue::Kind>;  // forest, id, kind
	std::unordered_map<u64, u32> m_species_of;          // by speciesKey(): forest, id and kind in one
	std::vector<Key> m_species_key;
	std::vector<std::array<scene::IMesh *, 5>> m_species_mesh; // each detail's, finest first
	std::unordered_map<v3s16, u32> m_foot;              // a plant's index by its foot
	// the meshes drawn (each one's buffers its commands), as last laid out
	std::vector<scene::IMesh *> m_mesh_list;
	u32 m_command_count = 0, m_most_buffers = 1;
	u64 m_catalogue = ~0ull;
	std::vector<u32> m_plant_block, m_plant_species; // each plant's slots, as uploaded
	struct Needed
	{
		u32 species;
		int level;
		float away; // its nearest plant's (nodes)
	};
	std::vector<Needed> m_needed; // what the plants are drawn at (ask), looked up in the catalogue by resolve
	bool m_needed_stale = true;
	std::chrono::steady_clock::time_point m_asked{};
	std::unordered_set<v3s16> m_waiting;
	u64 m_asks = 0;
};

} // namespace plants
