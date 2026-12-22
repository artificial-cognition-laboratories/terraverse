// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/sward/lay.h"
#include "src/client/world/jobs/runner.h"
#include <unordered_map>
#include <vector>

class ClientMap;

namespace frame { class Budget; }

namespace sward {

/*
	The grass in reach (sprint 170): every sward the map's drawn blocks keep
	within reach of the camera, laid out as tufts (Lay) by a worker, the
	nearest blocks first, and kept till the block's next mesh (a dig, a light
	change, a new detail all remesh it). As plants::Found, for the ground's
	own grass: only near, where it's drawn.
*/
class Fields
{
public:
	struct Opts
	{
		const NodeDefManager *ndef;
		frame::Budget &budget; // the frame's time for what can wait: the scan a share of it
		const flora::Forests &forests; // a small plant's cell (Lay)
	};
	explicit Fields(Opts o) : o(o) {}

	// From the map's drawn blocks, round the camera (nodes) out to `reach` (nodes): the stale queued, those gone let
	// go. A share a frame: call it each frame while scanning().
	void scan(ClientMap &map, v3f camera, float reach);
	bool scanning() const { return m_scan.on; }
	// Each frame: what the worker's laid taken in, if it's done, and the nearest still to lay handed to it.
	void step(ClientMap &map, v3f camera);
	// Changes each time a block's tufts do (or it's let go)
	u64 generation() const { return m_generation; }
	// Each kept block's tufts, and the generation they last changed at: f(block, tufts, changed)
	template <class F> void eachBlock(F &&f) const
	{
		for (const auto &[bp, kept] : m_kept)
			f(bp, kept.tufts, kept.changed);
	}
	// A kept block's tufts, none if it isn't kept
	const std::vector<Tuft> *block(v3s16 bp) const;

private:
	using Swards = std::vector<Lay::Ground>;
	Opts o;
	struct Kept
	{
		const void *mesh = nullptr;
		u16 made = 0;
		std::vector<Tuft> tufts;
		u64 changed = 0;
		bool seen = false;
	};
	struct Ask
	{
		const void *mesh;
		u16 made;
		Swards swards;
	};
	struct Job
	{
		v3s16 bp;
		Ask ask;
		blocks::Around around;
		std::vector<Tuft> laid;
	};
	void visit(ClientMap &map, v3s16 bp);
	u64 m_generation = 0;
	std::unordered_map<v3s16, Kept> m_kept;
	std::unordered_map<v3s16, Ask> m_asked;
	std::vector<Job> m_jobs; // the worker's, while it runs
	struct Scan
	{
		bool on = false;
		std::vector<v3s16> blocks;
		size_t next = 0;
		v3f camera;
		float reach = 0;
	} m_scan;
	jobs::Runner m_runner{ "Grass laid" }; // last: waited for before what it reads goes
};

} // namespace sward
