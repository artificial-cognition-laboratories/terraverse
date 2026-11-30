// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/sim/water/take.h"
#include "src/client/world/sim/water/region.h"

#include "src/client/world/jobs/runner.h"
#include "src/client/world/sim/water/faces.h"
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <CMeshBuffer.h>

class ClientMap;
class NodeDefManager;
namespace video { class IVideoDriver; }

namespace frame { class Budget; }

namespace liquids {

class Grid;
class Snapshot;

/*
	Liquid drawn flat, a mesh per map block (sprint 81): each node's fill as a
	surface over its open space at the height that much liquid stands at, and
	sides where it stands above what's beside it; and the sea's full blocks
	where they can be seen, so the sea meets the shore's fills. A changed fill
	glides to its new level. What the grid draws, it leaves.
	A block's mesh is built on its own thread from what's held of the map
	round it (Snapshot, sprint 133), a frame behind, and taken in at the next
	frame's rebuild; one running past a frame is never waited for.
*/
class Flat
{
public:
	struct Opts
	{
		const NodeDefManager &ndef;
		const Grid &grid;
		frame::Budget &budget; // the frame's time for what can wait: its takes and builds a share of it
	};
	explicit Flat(Opts o);
	~Flat();
	Flat(const Flat &) = delete;
	Flat &operator=(const Flat &) = delete;

	// A frame's start: the blocks whose fills changed, and whose nodes did (or
	// that arrived), taken; levels glide; blocks unloaded are let go. Whether
	// the day's light changed (each tile's drawn again by it).
	bool begin(const std::unordered_set<v3s16> &changed, const std::unordered_set<v3s16> &ground, ClientMap &map,
			const HeldWater &held, v3f camera, u32 daynight, float dtime);
	// Blocks whose liquid the grid let go of (drawn again at once, else a gap)
	// and took (drawn again too: till the flat mesh lets go of it both draw it)
	void letGo(const std::vector<v3s16> &blocks);
	void taken(const std::vector<v3s16> &blocks);
	// The blocks to draw again, so long a frame at most (the rest wait for the
	// next): how many there were
	size_t rebuild(ClientMap &map, u32 daynight, bool hurrying);
	void render(video::IVideoDriver *driver, v3s16 offset);
	// Map blocks it has liquid of
	size_t blocks() const { return m_blocks.size(); }

private:
	struct Block
	{
		std::unordered_map<u16, Shown> nodes; // by position in the block
		scene::SMeshBuffer *mesh = nullptr;
		bool gliding = false;
		float rise = 0; // its river's, as it was drawn (nodes)
	};

	void forgetIfDry(v3s16 blockpos);
	// A block's liquid to take, handed to the thread with the blocks round it (take::of), and what it found
	struct Take
	{
		v3s16 blockpos;
		bool ground;
		std::unordered_map<u16, Shown> was;
		std::unique_ptr<Region> region; // (let go of on the main thread: it holds blocks)
		take::Taken taken;
	};
	// A block's build, handed to the thread: what it's built from, and what it made
	struct Job
	{
		v3s16 blockpos;
		std::unordered_map<u16, Shown> nodes;
		std::unique_ptr<Snapshot> snapshot; // (let go of on the main thread: it holds blocks)
		u32 daynight;
		scene::SMeshBuffer *mesh = nullptr;
	};
	void adopt();
	void dropJobs();

	const NodeDefManager &m_ndef;
	const Grid &m_grid;
	frame::Budget &m_budget;
	Faces m_faces;
	std::unordered_map<v3s16, Block> m_blocks;
	std::unordered_set<v3s16> m_rebuild; // this frame's
	// blocks whose liquid (or ground: the sea looked at again) changed, still to be taken: a frame's share each
	std::unordered_map<v3s16, bool> m_to_take; // its ground's too
	std::unordered_set<v3s16> m_relit;   // to draw again by the day's light, a few a frame
	std::unordered_set<v3s16> m_reflat;  // to draw again: the grid took their liquid, or the last frame ran out of time
	std::unordered_set<v3s16> m_unowned; // ... the grid let go of it: drawn again at once (else a gap)
	v3f m_camera;
	HeldWater m_held; // this frame's: a river's top stands at its field, a lake's at its block's rise
	// how far the map's blocks are drawn (nodes): past it the far view draws
	// the sea, so the flat sea stops where they do
	float m_range = 0;
	float m_relight = 0; // s until the light's looked at again
	float m_unload_check = 0; // s till its blocks are looked for in the map again
	static constexpr float UNLOAD_EVERY = 0.5f;
	u32 m_daynight = 0;  // the day's light it was last drawn by
	std::vector<Job> m_jobs; // handed to m_runner; the main thread's again once it's idle
	std::vector<Take> m_takes, m_taking; // to hand to it, and handed
	jobs::Runner m_runner{ "Water flat" }; // last: stopped first
};

} // namespace liquids
