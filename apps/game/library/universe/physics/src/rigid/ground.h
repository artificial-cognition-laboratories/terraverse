// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/src/rigid/jolt.h"
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <Jolt/Physics/Body/BodyID.h>
#include "src/engine/platform/threading/pool.h"
#include <future>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace JPH {
class BodyInterface;
}

namespace physics::detail {

/*
	The ground under what moves (sprint 144, out of world.cpp): a static body a map block, built
	from what the world says is solid there, on workers ahead of need, kept while something's near
	and let go after. Changed ground stands as it was till its new shape's made.
*/
class Ground
{
public:
	enum class Want { NOW, AHEAD }; // NOW: built before it returns
	struct Opts
	{
		const World::Opts &world;  // its ground (or read): what's solid, a block at a time
		JPH::BodyInterface &bodies;
		JPH::ObjectLayer layer;
		std::function<void()> wake; // ground's changed under whatever may stand on it
	};
	explicit Ground(Opts o);
	~Ground();

	// The block built (if it isn't), kept a while longer; false: not loaded, or its shape's still
	// being made.
	bool at(v3s16 block, Want want);
	// A step's worth read ahead is done with (each character gets its share).
	void readAhead() { reads_ahead = 0; }
	// A step's end: what's long unneeded let go.
	void sweep();
	void changed(v3s16 block);
	// "not built", "empty" or "built": for what's wrong when a copy parts from its original
	const char *state(v3s16 block) const;
	size_t size() const { return m_blocks.size(); }

private:
	Opts m_opts;
	struct Block
	{
		BodyID body; // invalid: nothing solid in it
		int unused = 0;
		std::future<RefConst<Shape>> making; // valid: its shape's being made on a worker
		bool stale = false; // changed: its body stands in till the new shape's made
	};
	std::map<s64, Block> m_blocks;
	// Shapes still being made for ground that's since changed or gone:
	// waited for, never used (a worker reads `hulls`)
	std::vector<std::future<RefConst<Shape>>> abandoned;
	int making = 0; // shapes being made, abandoned ones too
	// a block's boxes are read here (the map's this thread's), up to tens
	// of ms in a forest: one block a step is read ahead, no more
	int reads_ahead = 0; // this step's
	// a block's shape took up to a quarter of a second (a forest's leaves,
	// a hillside's hulls): made ahead on workers, where a character's going,
	// so it's there when it's needed. What's needed now is waited for (the
	// steps stay deterministic: ground is never late). Only so many at once
	static constexpr int MAKING_AHEAD = 4;
	// With Opts::read a read's the map's thread a copy, the rest a worker's: much more ahead
	static constexpr int MAKING_AHEAD_SPLIT = 16, READS_AHEAD_SPLIT = 8;


	// Shaped ground (a slope, a wedge, a corner) comes as a node's worth of
	// sixteenth slices: a staircase a wheel hops down. A node of slices
	// whose hull is near enough what they fill is the hull (the slope that's
	// drawn), and its slices are taken out; a node cut hollow keeps them.
	// Each node's hull by its slices (sprint 85: a block's ground was built
	// again with each change to it, a hull a sloped node, and smoothed sand
	// is a few shapes many times): the hull, or none if its slices stay
	std::unordered_map<std::string, Ref<ShapeSettings>> hulls;
	std::mutex hulls_lock; // shapes are made on workers


	std::optional<World::Opts::GroundRead> readOf(v3s16 block, Want want);
	void make(Block &g, World::Opts::GroundRead read);
	void forget(Block &g);
	void reap();
	void slopes(std::vector<aabb3f> &boxes, std::vector<std::pair<Vec3, Ref<ShapeSettings>>> &parts);
	RefConst<Shape> shapeOf(GroundParts &ground);
	Ref<ShapeSettings> solidOf(const std::vector<v3f> &points);
	BodyID add(v3s16 block, RefConst<Shape> shape);
	void drop(Block &g);

	// where ground's shapes are made (make): last, so it's gone before what its work reads
	threading::Pool m_pool{ { "Physics ground", 2 } };
};

} // namespace physics::detail
