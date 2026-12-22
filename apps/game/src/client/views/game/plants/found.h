// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/plants/place.h"
#include "src/client/views/game/plants/standing.h"
#include "src/client/world/jobs/runner.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include <optional>
#include <unordered_map>
#include <vector>

class ClientMap;
class MapBlock;
class NodeDefManager;

namespace frame { class Budget; }

namespace plants {

/*
	The plants in view: every sprig the blocks the map draws keep, within
	its range (a small plant only near), each lit by the brightest of a few
	nodes up it. Plants are found among the blocks with meshes: one whose
	foot's block isn't drawn isn't. A block's plants are placed once per
	mesh it's given (a dig, a light change, a new detail all remesh it) and
	kept till the next, a block showing what it had meanwhile.
	The scan (a few times a second) only finds what's stale; placing is a
	worker's (Place, from the blocks round it held: sprint 132), nearest
	first, taken in whenever it's done.
*/
class Found
{
public:
	struct Opts
	{
		const NodeDefManager *ndef;
		frame::Budget &budget; // the frame's time for what can wait: the scan a share of it
		const flora::Forests &forests; // a small plant's size, for its cell (Place)
	};
	explicit Found(Opts o) : o(o) {}

	// From the map's drawn blocks, round the camera (nodes) out to `range` (nodes), small plants out to `whole_most`:
	// the blocks whose plants are stale queued to be placed, those gone let go. A share a frame: call it each frame
	// while scanning() (what it began with kept till it's done).
	void scan(ClientMap &map, v3f camera, float range, float whole_most);
	bool scanning() const { return m_scan.on; }
	// Each frame: what the worker's placed taken in, if it's done, and the nearest still to place handed to it.
	void step(ClientMap &map, v3f camera);
	// Every kept block's plants in one list (the CPU's draw: made again only when asked after a change)
	const std::vector<Standing> &all();
	// Changes each time a block's plants do (or it's let go)
	u64 generation() const { return m_generation; }
	// Each kept block's plants, and the generation they last changed at: f(block, standing, changed)
	template <class F> void eachBlock(F &&f) const
	{
		for (const auto &[bp, kept] : m_kept)
			f(bp, kept.standing, kept.changed);
	}
	// A kept block's plants, none if it isn't kept
	const std::vector<Standing> *block(v3s16 bp) const;
	// The plant standing at a foot, none if none's kept there
	const Standing *at(v3s16 foot) const;
	// The plants of the blocks within `reach` (nodes) of any of `points` (nodes)
	std::vector<Standing> near(const std::vector<v3f> &points, float reach) const;
	// The kept blocks whose plants are placed, and those still to be
	std::vector<v3s16> done() const;
	std::vector<v3s16> left() const;
	// Where it's drawn: its block's transform (an atlas's, or the block's place less the scene's origin `offset`), then
	// its own. None if its block isn't drawn (an atlas's seam).
	static std::optional<core::matrix4> worldOf(const Standing &p, ClientMap &map, v3s16 offset);
	// ... its block's alone (a plant's is it times Standing::local): plants come a block at a time, so found once a block
	static std::optional<core::matrix4> blockWorld(v3s16 block, ClientMap &map, v3s16 offset);

private:
	using Plants = std::vector<Rooted>;
	Opts o;
	// A block's plants, as of what it and the blocks round it held (sprint 181: MapBlock::changes, not its mesh)
	struct Kept
	{
		u64 key = ~0ull; // (a new one's is none: it's placed)
		bool whole = false; // its small plants too (it was near)
		std::vector<Standing> standing;
		u64 changed = 0;      // the generation its plants last changed at
		bool seen = false;    // in the last scan: one not is dropped
		bool waiting = false; // queued or being placed
	};
	// A block to place: as of which mesh, and its plants
	struct Ask
	{
		u64 key;
		Plants plants;
	};
	// One the worker has: what it read, and what it placed
	struct Job
	{
		v3s16 bp;
		Ask ask;
		blocks::Around around;
		std::vector<Standing> placed;
	};
	std::vector<Standing> m_all;
	u64 m_all_of = ~0ull; // the generation m_all is
	u64 m_generation = 0;
	std::unordered_map<v3s16, Kept> m_kept;
	std::unordered_map<v3s16, Ask> m_asked; // queued, by block
	std::vector<Job> m_jobs;                // the worker's, while it runs; taken in on the main thread
	void visit(ClientMap &map, v3s16 block);
	struct Scan
	{
		bool on = false;
		std::vector<v3s16> blocks; // the map's, as it began
		size_t next = 0;
		v3f camera;
		float range = 0, whole = 0;
	} m_scan;
	// last: the worker, waited for before what it reads goes
	jobs::Runner m_runner{ "Plants placed" };
};

} // namespace plants
