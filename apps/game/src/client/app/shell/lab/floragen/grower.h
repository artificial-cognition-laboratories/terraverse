// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/floragen/specimen.h"
#include "src/client/views/scenes/quads.h"
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace lab::floragen {

// How a plant's drawn: as the game draws it (the world's voxels, a crown's at eighths), its finest mesh, or the whole
// plant laid in voxels a block, half a block or a quarter across (2026-12-22: how a tree would read on whole blocks).
enum class Look { Game, Fine, Block1, Block2, Block4 };
// (each look's name on the bridge, by Look)
constexpr const char *LOOKS[] = { "game", "fine", "block1", "block2", "block4" };

// A specimen grown and meshed: what the views draw.
struct Plant
{
	bool lives = false;
	const char *why = ""; // what it can't bear, if it doesn't live
	bool cover = false;   // a cover (moss, turf): a patch, nothing to draw
	bool huge = false;    // too big to draw, even in whole blocks (its leaves' cells past CELLS_MOST)
	int32_t grain = 0;    // its leaves' voxels to a block, as drawn
	size_t leaves = 0;
	shell::Quads::Mesh mesh;
	aabb3f box{ v3f(0), v3f(0) }; // round its quads, from its foot node's floor middle
	// the ground it grew on (each column's height), drawn round it; its lowest and highest tops there, blocks
	flora::Ground ground;
	shell::Quads::Mesh land;
	float low = 0, high = 0;
};

/*
	Grows the lab's plants on workers: a tree takes tens of ms, and the
	window shows two dozen at once. Asked each frame for what each view
	shows; gives what's grown, and grows the rest newest-asked first. What
	it grows is kept by the specimen's hash and look (the most recent few
	dozen).
*/
class Grower
{
public:
	struct Opts
	{
		int workers;
	};
	explicit Grower(Opts opts);
	~Grower();

	// The plant, if it's grown; else null, and it's grown soon. `hash` is the specimen's (specimen::hash). Main thread.
	std::shared_ptr<const Plant> get(uint64_t hash, const Specimen &specimen, Look look);
	// Nothing asked for before now is still wanted (the bench moved on).
	void forget();

private:
	struct Job
	{
		uint64_t key;
		Specimen specimen;
		Look look;
	};
	void work();

	std::mutex m_lock;
	std::condition_variable m_wake;
	bool m_stop = false;
	std::deque<Job> m_queue;
	std::map<uint64_t, std::shared_ptr<const Plant>> m_grown;
	std::map<uint64_t, uint64_t> m_used; // by key: when it was last asked for
	std::map<uint64_t, bool> m_asked;    // queued or growing
	uint64_t m_clock = 0;
	std::vector<std::thread> m_workers; // last: they start once the rest is built
};

} // namespace lab::floragen
