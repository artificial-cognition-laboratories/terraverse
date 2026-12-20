// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/platform/util/data/spans.h"
#include "src/engine/platform/util/math/numeric.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include <SMaterial.h>
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

class AtlasView;
class MapBlock;
class MapBlockMesh;
namespace scene { struct SViewFrustum; }
namespace video { class IVideoDriver; }

/*
	The map's blocks drawn as the GPU chooses (sprint 137): every block of the
	draw list whose opaque buffers are all in the near arena is held on the
	card (its middle, its bounds, a draw command a buffer, by material),
	written again only when its mesh changes. Each frame a compute shader
	(blocks_cull) works each block's transform out from the eye's (the
	planet's: every block's is the eye's turn, moved to its middle), culls it
	by the view, and turns its commands on or off; each material is then one
	call. The CPU's per-block work each frame is left to the blocks with
	something it still draws: transparent buffers, the marched ground, an
	animated texture, a buffer not in the arena.
*/
class GpuBlocks
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
	};
	// None where the driver can't (no near arena or compute), or the setting (map_gpu) says not: the CPU draws them all
	static std::unique_ptr<GpuBlocks> boot(Opts o);
	~GpuBlocks();
	GpuBlocks(const GpuBlocks &) = delete;
	GpuBlocks &operator=(const GpuBlocks &) = delete;

	// Where the scene's drawn from: the planet's eye (none off a planet), the mesh grid, the scene's origin (nodes)
	struct Eye
	{
		AtlasView *atlas;
		MeshGrid grid;
		v3s16 offset;
	};
	// A block of the draw list the CPU still draws something of (held: its opaque buffers are the GPU's)
	struct Left
	{
		v3s16 pos;
		MapBlock *block;
		bool held;
	};
	// The draw list taken in (`made`: changes each time it's made anew): what's newly drawable held, what's changed or
	// gone let go. The blocks the CPU still draws something of.
	const std::vector<Left> &sync(const std::vector<std::pair<v3s16, MapBlock *>> &drawlist, u64 made, const Eye &eye);
	// The held blocks culled and drawn, a call a material, each made ready by `ready` (an instanced twin, as NearDraws)
	void draw(const scene::SViewFrustum &frustum, const Eye &eye, const std::function<void(video::SMaterial &)> &ready);

private:
	explicit GpuBlocks(Opts o);
	struct Block;
	struct Command;
	// A material's commands: a run a buffer, each block's together
	struct Group
	{
		video::SMaterial material;
		Spans spans;
		std::vector<Command> commands;
	};
	struct Held
	{
		const MapBlockMesh *mesh;
		u16 made;
		u32 slot;                                     // in the blocks' buffer (NONE: nothing opaque)
		std::vector<std::array<u32, 3>> runs; // (group, its span: first, count)
	};
	enum class Hold { Held, Later, Never };
	Hold hold(v3s16 pos, MapBlock *block, const Eye &eye);
	void release(v3s16 pos);
	void releaseAll();
	void upload();
	u32 group(const video::SMaterial &material);
	std::optional<v3f> centre(v3s16 pos, const Eye &eye) const; // from the anchor, nodes
	void ensure(u32 &buffer, size_t &have, size_t bytes);

	Opts o;
	u32 m_program = 0;
	u32 m_blocks = 0, m_commands = 0, m_instances = 0, m_visible = 0;
	size_t m_blocks_n = 0, m_commands_n = 0, m_instances_n = 0, m_visible_n = 0;
	std::vector<Block> m_slots; // the blocks' buffer, as written
	std::vector<u32> m_free_slots;
	std::vector<Group> m_groups;
	std::unordered_map<v3s16, Held> m_held;
	std::unordered_map<v3s16, std::pair<const MapBlockMesh *, u16>> m_never; // not drawable here, as of that mesh
	std::vector<Left> m_left;
	u64 m_made = ~0ull;
	bool m_dirty = false;
	// every block's middle is kept from here (the planet's, in nodes): floats near the eye stay exact
	std::optional<terragen::Atlas::Vec> m_anchor;
};
