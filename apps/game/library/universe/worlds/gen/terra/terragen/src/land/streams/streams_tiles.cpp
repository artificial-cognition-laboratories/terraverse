// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A level's passes in tiles (sprint 141, phase 9): its nodes, then where each
// drains (any way out, then ahead), then the water through each, then its
// edges, each built TILE³ cubes at once into a flat array by one thread and
// never changed after. A pass reads only earlier passes and coarser levels, so
// a builder never waits on its own pass: threads share no memo and no lock but
// a tile's once, and nothing is worked out twice.
#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/streams/streams.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/streams/streams_detail.h"
#include <algorithm>
#include <thread>

namespace terragen {

using namespace streams;

namespace {

// This thread's tiles of each level's passes, of one Streams (another's
// clears them): direct-mapped by key, TILE_SLOTS each, so a read's every tile
// round it is found without a lock
struct Holder
{
	struct Slot
	{
		uint64_t key = UINT64_MAX;
		std::shared_ptr<const Streams::Tile> tile;
	};
	uint64_t owner = 0;
	std::array<std::array<std::array<Slot, TILE_SLOTS>, 5>, MOST_LEVELS + 1> slots;
};
thread_local Holder holder;

// whether the ground passes near a cube of side S (its middle within 2S of it, by squares)
struct Ground
{
	int64_t S;
	__int128 inner, outer;
	Ground(int64_t radius, int64_t S) : S(S)
	{
		const __int128 R = (__int128)radius << SUB;
		inner = R > 2 * S ? (R - 2 * S) * (R - 2 * S) : 0;
		outer = (R + 2 * S) * (R + 2 * S);
	}
	bool near(int64_t a, int64_t b, int64_t c) const
	{
		const __int128 x = a * S + S / 2, y = b * S + S / 2, z = c * S + S / 2, r2 = x * x + y * y + z * z;
		return r2 >= inner && r2 <= outer;
	}
};

int64_t within(int64_t a) { return a - floorDiv(a, TILE) * TILE; }

size_t indexOf(int64_t i, int64_t j, int64_t l)
{
	return (size_t)((within(i) * TILE + within(j)) * TILE + within(l));
}

} // namespace

Streams::Node Streams::node(int level, int64_t i, int64_t j, int64_t l) const
{
	return tileAt(level, Pass::Nodes, i, j, l).nodes[indexOf(i, j, l)];
}

Streams::Choice Streams::choice(int level, int64_t i, int64_t j, int64_t l, Look look) const
{
	return tileAt(level, look == Look::Here ? Pass::Here : Pass::Ahead, i, j, l).choices[indexOf(i, j, l)];
}

int64_t Streams::area(int level, int64_t i, int64_t j, int64_t l) const
{
	return tileAt(level, Pass::Areas, i, j, l).areas[indexOf(i, j, l)];
}

std::shared_ptr<const Streams::Branch> Streams::grown(int level, int64_t i, int64_t j, int64_t l) const
{
	stages::count(stages::Count::HeadLookups);
	return tileAt(level, Pass::Edges, i, j, l).edges[indexOf(i, j, l)];
}

// (read at once, before anything else is asked: a later ask may drop the slot)
const Streams::Tile &Streams::tileAt(int level, Pass pass, int64_t i, int64_t j, int64_t l) const
{
	static_assert((size_t)Pass::Count == 5, "Holder's slots: one per pass");
	const int64_t ti = floorDiv(i, TILE), tj = floorDiv(j, TILE), tl = floorDiv(l, TILE);
	const uint64_t key = keyOf(ti, tj, tl);
	Holder &h = holder;
	if (h.owner != m_owner) {
		for (auto &passes : h.slots)
			for (auto &slots : passes)
				slots = {};
		h.owner = m_owner;
	}
	const size_t at = (size_t)((uint64_t)((ti * 0x9e3779b97f4a7c15ull) ^ (tj * 0xc2b2ae3d27d4eb4full) ^ (tl * 0x165667b19e3779f9ull)) >> 40) % TILE_SLOTS;
	{
		Holder::Slot &s = h.slots[(size_t)level][(size_t)pass][at];
		if (s.key == key && s.tile)
			return *s.tile;
	}
	std::shared_ptr<const Tile> got = obtain(level, pass, ti, tj, tl, Wait::Yes);
	// (building read other passes and levels, never this one's slots)
	Holder::Slot &s = holder.slots[(size_t)level][(size_t)pass][at];
	s = { key, std::move(got) };
	return *s.tile;
}

// A tile: found, or built here when no one has begun it; one someone else is
// building waited for (Wait::Yes), or passed by (Wait::No: null)
std::shared_ptr<const Streams::Tile> Streams::obtain(int level, Pass pass, int64_t ti, int64_t tj, int64_t tl, Wait wait) const
{
	const uint64_t key = keyOf(ti, tj, tl);
	Kept::Tiles &tiles = m_kept->tiles[(size_t)level][(size_t)pass];
	std::promise<std::shared_ptr<const Tile>> building;
	std::shared_future<std::shared_ptr<const Tile>> built;
	bool mine = false;
	{
		std::lock_guard<std::mutex> hold(tiles.lock);
		const auto it = tiles.built.find(key);
		if (it != tiles.built.end()) {
			it->second.asked = ++tiles.tick;
			built = it->second.built;
			if (wait == Wait::No && built.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
				return nullptr;
		} else {
			mine = true;
			built = building.get_future().share();
			// (past the budget the least recently asked for half that's finished
			// goes: whoever holds one keeps it till they're done)
			if (tiles.built.size() >= TILES_KEPT) {
				std::vector<uint64_t> asked;
				for (const auto &e : tiles.built)
					asked.push_back(e.second.asked);
				std::nth_element(asked.begin(), asked.begin() + asked.size() / 2, asked.end());
				const uint64_t cut = asked[asked.size() / 2];
				for (auto e = tiles.built.begin(); e != tiles.built.end();)
					if (e->second.asked < cut && e->second.built.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
						e = tiles.built.erase(e);
					else
						++e;
			}
			tiles.built.emplace(key, Kept::Tiles::Entry{ built, ++tiles.tick });
		}
	}
	if (mine) {
		try {
			building.set_value(makeTile(level, pass, ti, tj, tl));
		} catch (...) {
			building.set_exception(std::current_exception());
			std::lock_guard<std::mutex> hold(tiles.lock);
			tiles.built.erase(key); // (asked again, tried again)
		}
	}
	return built.get();
}

// Before a tile's built, the tiles it reads that no one has begun, built here:
// from a place of this thread's own, so threads asking at once split them
// rather than queue on one builder each (those someone else has begun are left
// to them, and waited for only when read)
void Streams::prepare(int level, Pass pass, int64_t ti, int64_t tj, int64_t tl, int64_t from, int64_t to) const
{
	const Ground g(m_radius, (m_spacing[(size_t)level] << SUB) * TILE);
	std::vector<std::array<int64_t, 3>> todo;
	for (int64_t a = ti + from; a <= ti + to; a++)
		for (int64_t b = tj + from; b <= tj + to; b++)
			for (int64_t c = tl + from; c <= tl + to; c++)
				if (g.near(a, b, c))
					todo.push_back({ a, b, c });
	if (todo.empty())
		return;
	const size_t start = std::hash<std::thread::id>{}(std::this_thread::get_id()) % todo.size();
	for (size_t k = 0; k < todo.size(); k++) {
		const auto &t = todo[(start + k) % todo.size()];
		obtain(level, pass, t[0], t[1], t[2], Wait::No);
	}
}

std::shared_ptr<const Streams::Tile> Streams::makeTile(int level, Pass pass, int64_t ti, int64_t tj, int64_t tl) const
{
	auto out = std::make_shared<Tile>();
	const size_t n = (size_t)(TILE * TILE * TILE);
	switch (pass) {
	case Pass::Nodes: out->nodes.resize(n); break;
	case Pass::Here: case Pass::Ahead: out->choices.resize(n); break;
	case Pass::Areas: out->areas.resize(n); break;
	case Pass::Edges: out->edges.resize(n); break;
	case Pass::Count: throw std::logic_error("streams: no such pass");
	}
	for (int64_t i = ti * TILE; i < (ti + 1) * TILE; i++)
		for (int64_t j = tj * TILE; j < (tj + 1) * TILE; j++)
			for (int64_t l = tl * TILE; l < (tl + 1) * TILE; l++) {
				const size_t k = indexOf(i, j, l);
				switch (pass) {
				case Pass::Nodes: out->nodes[k] = makeNode(level, i, j, l); break;
				case Pass::Here: out->choices[k] = makeChoice(level, i, j, l, Look::Here); break;
				case Pass::Ahead: out->choices[k] = makeChoice(level, i, j, l, Look::Ahead); break;
				case Pass::Areas: out->areas[k] = upstream(level, i, j, l, AREA_REACH); break;
				case Pass::Edges: {
					const stages::Timer timer(stages::Stage::StreamsGrow);
					out->edges[k] = edge(level, i, j, l);
					break;
				}
				case Pass::Count: break;
				}
			}
	return out;
}

} // namespace terragen
