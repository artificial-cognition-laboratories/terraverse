// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/render/map/detail/sight.h"
#include "src/client/views/game/plants/catalogue.h"
#include "src/client/views/game/plants/cull.h"
#include "src/client/views/game/plants/gpu_buffer.h"
#include "src/client/views/game/plants/standing.h"
#include "src/client/views/game/plants/found.h"
#include "src/engine/platform/util/data/spans.h"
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
	drawn meanwhile). A plant being bent is left out (Touch draws it). Two
	looks are culled each frame (Cull): the eye's, drawn, and the sun's,
	coarser, cast into the shadow map (sprint 160).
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
		const Found &found; // every plant found, a block at a time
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
	// Into the sun's shadow map (sprint 160): what's about `centre` (the scene, BS) out to `reach` (BS), at 4 voxels a
	// node or coarser, drawn with `depth`, the shadow map's instanced depth shader. The plants as last drawn.
	struct Cast
	{
		v3f centre;
		float reach;
		video::E_MATERIAL_TYPE depth;
	};
	void cast(const Cast &c);
	// What the last cast chose, drawn again by `type` with the view and projection set: both sides, depth tested (the
	// canopy, from above, sprint 162)
	void again(video::E_MATERIAL_TYPE type);
	// The blocks with a plant no mesh is made for yet (the far view's plants stay there meanwhile)
	const std::unordered_set<v3s16> &waiting() const { return m_waiting; }
	// Changes each time the meshes are asked for again (waiting() with them)
	u64 asks() const { return m_asks; }

private:
	struct Plant;
	struct Species;
	void upload(const Frame &f);
	void place(const Frame &f);
	void hide(const std::vector<v3s16> &bent);
	void hold(v3s16 bp, const std::vector<Standing> &standing, u64 changed);
	void release(v3s16 bp);
	bool read();
	void resolve();
	void table();
	Cull::Shared shared() const;

	Opts o;
	u32 m_program = 0;
	// the GPU's buffers both looks share
	GpuBuffer m_plants, m_blocks, m_species, m_meshes, m_hidden, m_wanted;
	u32 m_hidden_count = 0;
	Cull m_eye, m_sun; // its two looks: what's drawn, and what casts a shadow
	// the eye's last look: the sun's picks its details alike
	float m_pixels = 1, m_whole_most = 0;
	v3f m_eye_at; // where the eye last drew from (scene, BS): the sun's look picks its details from there too
	// what's found, as uploaded: each block's plants a span of slots, written again only when its plants change (all
	// of them each time a block's did was 11 ms a time, twice a second, running into new land)
	u64 m_found = ~0ull;
	std::vector<Plant> m_slots;  // the GPU's plants, as written (a free one's species NONE)
	std::vector<v3s16> m_feet;   // each slot's plant's foot
	Spans m_spans;               // each block's run of slots
	struct Held
	{
		u32 first, count; // its span of slots
		u32 slot;         // its slot in m_blocks_at (and the blocks' buffer)
		u64 changed;      // its plants' generation, as held
		std::vector<u32> kinds; // the species of its plants, each once
	};
	std::unordered_map<v3s16, Held> m_held;
	std::vector<v3s16> m_blocks_at;  // each block slot's (a free one's NO_BLOCK)
	std::vector<u32> m_free_blocks;  // the block slots free
	using Key = std::tuple<u32, u32, Catalogue::Kind, std::string>; // forest, id, kind, picked (sprint 178)
	std::map<Key, u32> m_species_of;
	std::vector<Key> m_species_key;
	std::vector<std::array<scene::IMesh *, 5>> m_species_mesh; // each detail's, finest first
	// the meshes drawn (each one's buffers its commands), as last laid out
	std::vector<scene::IMesh *> m_mesh_list;
	u32 m_most_buffers = 1;
	u64 m_catalogue = ~0ull;
	struct Needed
	{
		u32 species;
		int level;
		float away; // its nearest plant's (nodes)
	};
	std::vector<Needed> m_needed; // what the plants are drawn at (the shader's, read back), looked up in the catalogue by resolve
	bool m_needed_stale = true;
	std::chrono::steady_clock::time_point m_asked{};
	bool m_reading = false;  // an ask's read back begun, not read yet
	u32 m_wanted_kinds = 0;  // the species it was asked of
	std::unordered_set<v3s16> m_waiting;
	// (sprint 181) each block slot's block and its Held::changed when last asked; the blocks read back all drawn since
	std::vector<std::pair<v3s16, u64>> m_asked_blocks;
	std::unordered_set<v3s16> m_drawn;
	u64 m_asks = 0;
};

} // namespace plants
