// Terraverse: the ground a body remembers, each node as it was when it was last seen.
#pragma once

#include "library/universe/entities/navigate/src/cell.h"
#include <functional>
#include <unordered_map>
#include <vector>

namespace navigate {

/*
	The memory round one place, to plan over: the chunks within REACH of it, never changed once taken, so it can be read
	on any thread. What's past it, or was never seen, is unknown.
*/
class Window
{
public:
	static constexpr int REACH = 6; // chunks each way
	static constexpr int SIDE = 2 * REACH + 1;

	Window(v3s16 middle, std::vector<std::shared_ptr<const Chunk>> chunks) : m_least(middle - v3s16(REACH, REACH, REACH)), m_chunks(std::move(chunks)) {}

	const Cell &at(v3s16 p) const
	{
		static const Cell UNKNOWN;
		const v3s16 c = chunkOf(p) - m_least;
		if (c.X < 0 || c.Y < 0 || c.Z < 0 || c.X >= SIDE || c.Y >= SIDE || c.Z >= SIDE)
			return UNKNOWN;
		const std::shared_ptr<const Chunk> &chunk = m_chunks[(c.Z * SIDE + c.Y) * SIDE + c.X];
		return chunk ? chunk->cells[indexIn(p)] : UNKNOWN;
	}

private:
	v3s16 m_least;
	std::vector<std::shared_ptr<const Chunk>> m_chunks;
};

class Memory
{
public:
	struct Opts
	{
		// The most chunks kept (40 KB each); past it, the furthest from the body are forgotten.
		size_t chunks = 1200;
	};
	Memory() : Memory(Opts{}) {}
	explicit Memory(Opts o) : m_opts(o) {}

	const Cell &at(v3s16 p) const;
	void set(v3s16 p, const Cell &cell);
	// A whole chunk at once: what's loaded, for a body that may know all of it.
	void set(v3s16 chunk, const std::shared_ptr<const Chunk> &cells);
	Window window(v3s16 round) const;
	// The furthest chunks from `from` forgotten, down to what's kept.
	void forget(v3s16 from);

	struct Found
	{
		v3s16 at;
		u16 what;
		float away; // nodes
	};
	// The nearest `count` nodes to `from`, within `within`, whose id `wanted` says yes to.
	std::vector<Found> find(v3f from, float within, size_t count, const std::function<bool(u16)> &wanted) const;
	// Every kind of node within `within` of `from`: how many, and the nearest of each.
	struct Kind
	{
		u16 what;
		int count;
		Found nearest;
	};
	std::vector<Kind> kinds(v3f from, float within) const;
	size_t chunks() const { return m_chunks.size(); }

private:
	// Copied before it's written if a window holds it.
	Chunk &own(v3s16 chunk);

	Opts m_opts;
	std::unordered_map<v3s16, std::shared_ptr<Chunk>> m_chunks;
};

} // namespace navigate
