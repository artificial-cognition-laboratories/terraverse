// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A level's regions (sprint 141, phase 5): its index of which branches pass
// each cube, built whole a region at a time by one thread, never changed after,
// and read through the reading thread's own few, so reads share no lock and no
// count. Filed exactly as a block of BLOCK³ cubes always was: a block's cubes
// hold the branches whose nodes are within HALO cubes of the block.
#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/streams/streams.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/streams/streams_detail.h"
#include <algorithm>
#include <unordered_set>

namespace terragen {

using namespace streams;

namespace {

// This thread's last regions of each level, of one Streams (another's clears them)
struct Reader
{
	struct Slot
	{
		uint64_t key = 0, used = 0;
		std::shared_ptr<const Streams::Region> region;
	};
	// each level's last cube asked round, and what's round it
	struct Around
	{
		bool valid = false;
		uint64_t key = 0;
		std::vector<const Streams::Branch *> branches;
		std::vector<std::shared_ptr<const Streams::Region>> held;
	};
	uint64_t owner = 0, tick = 0;
	std::array<std::array<Slot, READER_SLOTS>, MOST_LEVELS + 1> slots;
	std::array<Around, MOST_LEVELS + 1> around;
};
thread_local Reader reader;

// every cube of a level's lattice the ground passes (its middle within S of
// it, by squares)
struct Ground
{
	int64_t S;
	__int128 inner, outer;
	Ground(int64_t radius, int64_t S) : S(S)
	{
		const __int128 R = (__int128)radius << SUB;
		inner = (R - S) * (R - S);
		outer = (R + S) * (R + S);
	}
	bool on(int64_t a, int64_t b, int64_t c) const
	{
		const __int128 x = a * S + S / 2, y = b * S + S / 2, z = c * S + S / 2, r2 = x * x + y * y + z * z;
		return r2 >= inner && r2 <= outer;
	}
};

struct Cube
{
	int64_t i, j, l;
};

bool blockOnGround(const Ground &g, int64_t bi, int64_t bj, int64_t bl);
// the nodes whose branches a region files (each block's, and HALO round it), once each
std::vector<Cube> headsOf(const Ground &g, int64_t ri, int64_t rj, int64_t rl);

} // namespace

// (safe to hold while reading: building a level's region reads only coarser
// levels, never evicting this level's slots, and a read spans at most
// READER_SLOTS regions, the least recently used always one it isn't reading)
const std::shared_ptr<const Streams::Region> &Streams::regionAt(int level, int64_t ri, int64_t rj, int64_t rl) const
{
	Reader &r = reader;
	if (r.owner != m_owner) {
		r.slots = {};
		r.around = {};
		r.owner = m_owner;
	}
	const uint64_t key = keyOf(ri, rj, rl);
	auto &slots = r.slots[(size_t)level];
	Reader::Slot *oldest = &slots[0];
	for (Reader::Slot &s : slots) {
		if (s.region && s.key == key) {
			s.used = ++r.tick;
			return s.region;
		}
		if (!s.region || (oldest->region && s.used < oldest->used))
			oldest = &s;
	}
	std::shared_ptr<const Region> got = fetch(level, ri, rj, rl);
	// (fetching may have read coarser levels, never this one's slots)
	*oldest = { key, ++r.tick, std::move(got) };
	return oldest->region;
}

const std::vector<const Streams::Branch *> &Streams::around(int level, int64_t ci, int64_t cj, int64_t cl, Held *held) const
{
	const uint64_t key = keyOf(ci, cj, cl);
	{
		Reader &r = reader;
		if (r.owner != m_owner) {
			r.slots = {};
			r.around = {};
				r.owner = m_owner;
		}
		if (r.around[(size_t)level].valid && r.around[(size_t)level].key == key) {
			if (held)
				held->insert(held->end(), r.around[(size_t)level].held.begin(), r.around[(size_t)level].held.end());
			return r.around[(size_t)level].branches;
		}
	}
	const int64_t S = m_spacing[(size_t)level] << SUB;
	const Ground g(m_radius, S);
	Reader::Around made;
	const Region *region = nullptr;
	int64_t ri = INT64_MIN, rj = 0, rl = 0;
	for (int64_t i = ci - 1; i <= ci + 1; i++)
		for (int64_t j = cj - 1; j <= cj + 1; j++)
			for (int64_t l = cl - 1; l <= cl + 1; l++) {
				if (!g.on(i, j, l))
					continue;
				const int64_t ni = floorDiv(i, BLOCK * REGION), nj = floorDiv(j, BLOCK * REGION), nl = floorDiv(l, BLOCK * REGION);
				if (!region || ni != ri || nj != rj || nl != rl) {
					const std::shared_ptr<const Region> &at = regionAt(level, ni, nj, nl);
					made.held.push_back(at);
					region = at.get();
					ri = ni; rj = nj; rl = nl;
				}
				const auto it = region->cubes.find(keyOf(i, j, l));
				if (it == region->cubes.end())
					continue;
				for (const Branch *b : it->second)
					if (std::find(made.branches.begin(), made.branches.end(), b) == made.branches.end())
						made.branches.push_back(b);
			}
	made.valid = true;
	made.key = key;
	if (held)
		held->insert(held->end(), made.held.begin(), made.held.end());
	Reader &r = reader;
	r.around[(size_t)level] = std::move(made);
	return r.around[(size_t)level].branches;
}

std::shared_ptr<const Streams::Region> Streams::fetch(int level, int64_t ri, int64_t rj, int64_t rl) const
{
	stages::count(stages::Count::IndexLookups);
	Kept::Regions &regions = m_kept->regions[(size_t)level];
	const uint64_t key = keyOf(ri, rj, rl);
	std::promise<std::shared_ptr<const Region>> building;
	std::shared_future<std::shared_ptr<const Region>> built;
	bool mine = false;
	{
		std::lock_guard<std::mutex> hold(regions.lock);
		const auto it = regions.built.find(key);
		if (it != regions.built.end()) {
			it->second.asked = ++regions.tick;
			built = it->second.built;
		} else {
			mine = true;
			built = building.get_future().share();
			// (past the budget, the least recently asked for that's finished goes:
			// whoever holds it keeps it till they're done)
			if (regions.built.size() >= REGIONS_KEPT) {
				auto oldest = regions.built.end();
				for (auto e = regions.built.begin(); e != regions.built.end(); ++e)
					if (e->second.built.wait_for(std::chrono::seconds(0)) == std::future_status::ready &&
							(oldest == regions.built.end() || e->second.asked < oldest->second.asked))
						oldest = e;
				if (oldest != regions.built.end())
					regions.built.erase(oldest);
			}
			regions.built.emplace(key, Kept::Regions::Entry{ built, ++regions.tick });
		}
	}
	if (mine) {
		try {
			building.set_value(made(level, ri, rj, rl));
		} catch (...) {
			building.set_exception(std::current_exception());
			std::lock_guard<std::mutex> hold(regions.lock);
			regions.built.erase(key); // (asked again, tried again)
		}
	}
	// (not ours and not done: build its edges' tiles no one has begun beside
	// its builder, rather than wait idle)
	// (one being read from what's kept needs no help)
	if (!mine && built.wait_for(std::chrono::seconds(0)) != std::future_status::ready && !keptRegion(level, ri, rj, rl)) {
		constexpr int64_t SPAN = BLOCK * REGION / TILE;
		prepare(level, Pass::Edges, ri * SPAN, rj * SPAN, rl * SPAN, -1, SPAN);
	}
	return built.get();
}

std::shared_ptr<Streams::Region> Streams::build(int level, int64_t ri, int64_t rj, int64_t rl) const
{
	const stages::Timer timer(stages::Stage::StreamsIndex);
	const int64_t S = m_spacing[(size_t)level] << SUB;
	const Ground g(m_radius, S);
	// (its edges' tiles begun here first where no one has, then grown
	// together: the filing below then only finds them)
	constexpr int64_t SPAN = BLOCK * REGION / TILE;
	static_assert(SPAN * TILE == BLOCK * REGION && HALO <= TILE, "a region's tiles, and HALO within one more");
	prepare(level, Pass::Edges, ri * SPAN, rj * SPAN, rl * SPAN, -1, SPAN);
	for (const Cube &h : headsOf(g, ri, rj, rl))
		grown(level, h.i, h.j, h.l);
	auto out = std::make_shared<Region>();
	std::unordered_set<const Branch *> kept;
	for (int64_t bi = ri * REGION; bi < (ri + 1) * REGION; bi++)
		for (int64_t bj = rj * REGION; bj < (rj + 1) * REGION; bj++)
			for (int64_t bl = rl * REGION; bl < (rl + 1) * REGION; bl++) {
				const int64_t i0 = bi * BLOCK, j0 = bj * BLOCK, l0 = bl * BLOCK;
				// (a block the ground doesn't pass has nothing filed: every point of
				// a branch is on the ground)
				if (!blockOnGround(g, bi, bj, bl))
					continue;
				for (int64_t a = i0 - HALO; a < i0 + BLOCK + HALO; a++)
					for (int64_t b = j0 - HALO; b < j0 + BLOCK + HALO; b++)
						for (int64_t c = l0 - HALO; c < l0 + BLOCK + HALO; c++) {
							if (!g.on(a, b, c))
								continue;
							const std::shared_ptr<const Branch> br = grown(level, a, b, c);
							if (!br)
								continue;
							uint64_t last = 0;
							for (const V &q : br->pts) {
								const int64_t i = floorDiv(q.x, S), j = floorDiv(q.y, S), l = floorDiv(q.z, S);
								if (i < i0 || i >= i0 + BLOCK || j < j0 || j >= j0 + BLOCK || l < l0 || l >= l0 + BLOCK)
									continue;
								const uint64_t k = keyOf(i, j, l);
								if (k == last)
									continue;
								last = k;
								std::vector<const Branch *> &in = out->cubes[k];
								if (in.empty() || in.back() != br.get())
									in.push_back(br.get());
								if (kept.insert(br.get()).second)
									out->keep.push_back(br);
							}
						}
			}
	return out;
}

namespace {

bool blockOnGround(const Ground &g, int64_t bi, int64_t bj, int64_t bl)
{
	for (int64_t a = bi * BLOCK; a < (bi + 1) * BLOCK; a++)
		for (int64_t b = bj * BLOCK; b < (bj + 1) * BLOCK; b++)
			for (int64_t c = bl * BLOCK; c < (bl + 1) * BLOCK; c++)
				if (g.on(a, b, c))
					return true;
	return false;
}

std::vector<Cube> headsOf(const Ground &g, int64_t ri, int64_t rj, int64_t rl)
{
	std::vector<Cube> out;
	std::unordered_set<uint64_t> seen;
	for (int64_t bi = ri * REGION; bi < (ri + 1) * REGION; bi++)
		for (int64_t bj = rj * REGION; bj < (rj + 1) * REGION; bj++)
			for (int64_t bl = rl * REGION; bl < (rl + 1) * REGION; bl++) {
				if (!blockOnGround(g, bi, bj, bl))
					continue;
				for (int64_t a = bi * BLOCK - HALO; a < (bi + 1) * BLOCK + HALO; a++)
					for (int64_t b = bj * BLOCK - HALO; b < (bj + 1) * BLOCK + HALO; b++)
						for (int64_t c = bl * BLOCK - HALO; c < (bl + 1) * BLOCK + HALO; c++)
							if (g.on(a, b, c) && seen.insert(keyOf(a, b, c)).second)
								out.push_back({ a, b, c });
			}
	return out;
}

} // namespace

} // namespace terragen
