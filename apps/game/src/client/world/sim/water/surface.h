// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/sim/water/types.h"
#include "src/client/world/jobs/runner.h"
#include "library/universe/worlds/gen/terra/rivers/rivers.h"
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace planet { class Atlas; }
namespace terragen { class World; }
namespace far { struct Horizon; }

namespace liquids {

// Each grid cell's rise as the server last sent it, kept as it was for a worker's read
using RiverRises = std::shared_ptr<const std::unordered_map<int32_t, rivers::Rise>>;

/*
	The rivers' surface on the client (sprint 134): the field (rivers::Field)
	over the map, read from the world code the far view reads, and the rises
	the server sends per grid cell (TOCLIENT_RIVERS). Whatever draws or swims
	in a river asks it, so they agree with the server's matter.

	A column's base is a terragen ground, too dear for the main thread (a
	river's blocks arriving hung the join): the main thread asks only for
	what's known (`known`) and what isn't is worked out on a worker, its map
	blocks handed back (`takeLearnt`) to be drawn again. A worker of its own
	(the flat water's) may wait for it (`at`).
*/
class RiverSurface
{
public:
	struct Opts
	{
		const planet::Atlas &atlas;
		const far::Horizon &horizon;
	};
	explicit RiverSurface(Opts o);
	~RiverSurface();

	// Cells' rises as the server sent them (the main thread's)
	void rose(const std::vector<std::pair<int32_t, rivers::Rise>> &cells);
	const RiverRises &rises() const { return m_rises; }

	// What a column's surface is, the map's sixteenths
	struct Read
	{
		bool known = false;          // its base worked out yet
		std::optional<float> surface; // none: no river's there
	};
	// Without waiting: one not known yet is asked for (any thread: the grid's scan reads it on the water's)
	Read known(s16 x, s16 z, const RiverRises &rises) const;
	// Waiting for it (a worker's)
	std::optional<float> at(s16 x, s16 z, const RiverRises &rises) const;
	// Columns of map blocks (y 0) whose columns' bases were worked out since last asked: to be drawn again
	// (the main thread's, a frame: what's asked since is handed to the runner)
	std::unordered_set<v3s16> takeLearnt();

private:
	const planet::Atlas &m_atlas;
	const far::Horizon &m_horizon;
	mutable std::mutex m_worlds_lock;
	mutable std::vector<std::shared_ptr<const terragen::World>> m_worlds; // by body, made when first read
	rivers::Field m_field;
	RiverRises m_rises;
	// the asks, worked out on the runner
	mutable std::mutex m_asked_lock;
	mutable std::unordered_set<int64_t> m_asked; // columns
	std::unordered_set<v3s16> m_learnt;           // (the runner's while it runs)
	jobs::Runner m_runner;

	const terragen::World &world(int body) const;
};

// The surface beside a column with none of its own (a stream's bank): its river neighbours' mean, or none.
// `wait`: a worker's (else what's known only)
std::optional<float> besideSurface(const RiverSurface &surface, const RiverRises &rises, s16 x, s16 z, bool wait = true);

// Held water as the client knows it: rivers by their surface, lakes by their blocks' rise
struct HeldWater
{
	const Rivers *rivers = nullptr;          // by map block: a lake's rise, the way a river runs
	const RiverSurface *surface = nullptr;   // none: a world terra didn't make
	RiverRises rises;                        // none: as generated (the debugger's, or nothing sent yet)
	bool wait = false;                       // a worker's: waits for a column's base (the main thread never does)
	// The surface of the held water whose top node is q, the map's sixteenths (a river's
	// not known yet: its node's top, till it's drawn again)
	float top(u8 param2, v3s16 q) const;
};

} // namespace liquids
