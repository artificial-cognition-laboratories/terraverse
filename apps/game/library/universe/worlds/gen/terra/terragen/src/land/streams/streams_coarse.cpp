// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The coarse levels' cut off a lattice (sprint 141, phase 6): their valleys
// are hundreds of blocks wide, so a column reads them between the nodes round
// it, each node cut exactly. Only the finer levels are cut column by column;
// the coarse are still visited for their water, whose line is exact. Nodes are
// made a page at a time, shared by every thread and kept on disk (sprint 151:
// each thread made its own, again as its few thousand slots turned over).
#include "library/universe/worlds/gen/terra/terragen/src/base/lattice.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/relief/amplify.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/streams/streams.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/streams/streams_detail.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/grid.h"
#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include <future>
#include <stdexcept>

namespace terragen {

using namespace streams;

namespace {

// pages kept in memory, every face's; past it the least recently asked for that's made goes (a reader holding it
// keeps it till done)
constexpr size_t PAGES_KEPT = 256;
// This thread's last few pages, of one Streams at a time: a column's four nodes are nearly always on one
constexpr size_t PAGE_SLOTS = 4;
struct Slots
{
	uint64_t owner = 0, tick = 0;
	struct Slot
	{
		uint64_t key = UINT64_MAX, used = 0;
		std::shared_ptr<const Streams::Page> page;
	};
	std::array<Slot, PAGE_SLOTS> slots;
};
thread_local Slots slots;

uint64_t pageKey(int face, int64_t pi, int64_t pj) { return (uint64_t)face << 60 | (uint64_t)pi << 30 | (uint64_t)pj; }
std::string pageName(int face, int64_t pi, int64_t pj);
std::string encode(const Streams::Page &page);
std::shared_ptr<Streams::Page> decode(const std::string &bytes);

} // namespace

Streams::Coarse Streams::coarseAt(const Place &p, int64_t above) const
{
	const lattice::Cell cell = lattice::cellOf(p, m_coarse_nodes);
	const auto node = [&](int64_t di, int64_t dj) -> const Page::Node & {
		return pageOf(cell.face, cell.i + di, cell.j + dj).at(cell.i + di, cell.j + dj);
	};
	const Page::Node &n00 = node(0, 0), &n10 = node(1, 0), &n01 = node(0, 1), &n11 = node(1, 1);
	// (the column's own surface over the nodes' carries the cut with it)
	const int64_t shift = above - lattice::lerp(cell, n00.top, n10.top, n01.top, n11.top);
	return { lattice::lerp(cell, n00.c.land, n10.c.land, n01.c.land, n11.c.land) + shift,
		lattice::lerp(cell, n00.c.lowest, n10.c.lowest, n01.c.lowest, n11.c.lowest) + shift };
}

// (the references stay good while the thread's slot holds the page: a column's four nodes are taken before
// another page could push it out, PAGE_SLOTS ≥ the 4 pages they can span)
const Streams::Page &Streams::pageOf(int face, int64_t i, int64_t j) const
{
	const int64_t pi = i / Page::PAGE, pj = j / Page::PAGE;
	const uint64_t key = pageKey(face, pi, pj);
	Slots &k = slots;
	if (k.owner != m_owner) {
		k.slots = {};
		k.owner = m_owner;
	}
	Slots::Slot *oldest = &k.slots[0];
	for (Slots::Slot &s : k.slots) {
		if (s.page && s.key == key) {
			s.used = ++k.tick;
			return *s.page;
		}
		if (!s.page || (oldest->page && s.used < oldest->used))
			oldest = &s;
	}
	*oldest = { key, ++k.tick, fetchPage(face, pi, pj) };
	return *oldest->page;
}

std::shared_ptr<const Streams::Page> Streams::fetchPage(int face, int64_t pi, int64_t pj) const
{
	Kept::Pages &pages = m_kept->pages;
	const uint64_t key = pageKey(face, pi, pj);
	std::promise<std::shared_ptr<const Page>> making;
	std::shared_future<std::shared_ptr<const Page>> made;
	bool mine = false;
	{
		std::lock_guard<std::mutex> hold(pages.lock);
		const auto it = pages.made.find(key);
		if (it != pages.made.end()) {
			it->second.asked = ++pages.tick;
			made = it->second.made;
		} else {
			mine = true;
			made = making.get_future().share();
			if (pages.made.size() >= PAGES_KEPT) {
				auto oldest = pages.made.end();
				for (auto e = pages.made.begin(); e != pages.made.end(); ++e)
					if (e->second.made.wait_for(std::chrono::seconds(0)) == std::future_status::ready &&
							(oldest == pages.made.end() || e->second.asked < oldest->second.asked))
						oldest = e;
				if (oldest != pages.made.end())
					pages.made.erase(oldest);
			}
			pages.made.emplace(key, Kept::Pages::Entry{ made, ++pages.tick });
		}
	}
	if (mine) {
		try {
			making.set_value(makePage(face, pi, pj));
		} catch (...) {
			making.set_exception(std::current_exception());
			std::lock_guard<std::mutex> hold(pages.lock);
			pages.made.erase(key); // (asked again, tried again)
		}
	}
	return made.get();
}

std::shared_ptr<Streams::Page> Streams::makePage(int face, int64_t pi, int64_t pj) const
{
	const std::string name = pageName(face, pi, pj);
	{
		const stages::Timer timer(stages::Stage::StreamsKept);
		if (const std::optional<std::string> bytes = loadKept(m_world.code().key(), name)) {
			std::shared_ptr<Page> page = decode(*bytes);
			page->counted();
			return page;
		}
	}
	auto page = std::make_shared<Page>();
	// (a face's nodes run 0..nodes, its last row and column the edge)
	page->i0 = pi * Page::PAGE;
	page->j0 = pj * Page::PAGE;
	page->w = std::min(Page::PAGE, m_coarse_nodes + 1 - page->i0);
	page->h = std::min(Page::PAGE, m_coarse_nodes + 1 - page->j0);
	if (page->w <= 0 || page->h <= 0)
		throw std::logic_error("terragen: a lattice page past its face");
	page->nodes.resize((size_t)(page->w * page->h));
	for (int64_t a = 0; a < page->w; a++)
		for (int64_t b = 0; b < page->h; b++) {
			const Place at = lattice::nodeAt(face, page->i0 + a, page->j0 + b, m_coarse_nodes);
			Page::Node &n = page->nodes[(size_t)(a * page->h + b)];
			n.top = ((int64_t)m_amplifier.field(at).base * m_height >> FRAC) + mulShift(depth(here(toV(at)), 0), UP, FRAC);
			n.c = coarseExact(at);
		}
	saveKept(m_world.code().key(), name, encode(*page));
	page->counted();
	return page;
}

Streams::Coarse Streams::coarseExact(const Place &p) const
{
	const V v = toV(p);
	const int64_t top = ((int64_t)m_amplifier.field(p).base * m_height >> FRAC) + mulShift(depth(here(v), 0), UP, FRAC);
	const Cut c = cut(v, { /* above */ top, /* upto */ m_coarse_levels, /* wet */ nullptr, /* within */ 0, /* lists */ nullptr, /* coarse */ nullptr,
			/* stage */ stages::Stage::StreamsLattice });
	// (uncut, its lowest is its land: so a column between cut and uncut fades)
	return { c.land, c.lowest == INT64_MAX ? c.land : c.lowest };
}

int64_t Streams::carve(const V &p, int upto) const
{
	// (exact, not off the lattices: a branch's points are scattered, each
	// read once, where a lattice's four nodes would each be worked out)
	const int64_t top = ((int64_t)m_amplifier.smooth(m_grid.eroded, toPlace(p)) * m_height >> FRAC) + mulShift(depth(here(p), 0), UP, FRAC);
	return cut(p, { /* above */ top, /* upto */ upto, /* wet */ nullptr, /* within */ 0, /* lists */ nullptr, /* coarse */ nullptr,
			/* stage */ stages::Stage::StreamsUnder }).land;
}

namespace {

constexpr uint8_t PAGE_FORMAT = 1;

std::string pageName(int face, int64_t pi, int64_t pj)
{
	return "lattice/" + std::to_string(face) + "/" + std::to_string(pi) + "_" + std::to_string(pj);
}

void put(std::string &out, uint64_t v)
{
	while (v >= 0x80) {
		out.push_back((char)(v | 0x80));
		v >>= 7;
	}
	out.push_back((char)v);
}
void putSigned(std::string &out, int64_t v) { put(out, ((uint64_t)v << 1) ^ (uint64_t)(v >> 63)); }
uint64_t get(const std::string &in, size_t &at)
{
	uint64_t v = 0;
	for (int shift = 0; shift < 64; shift += 7) {
		if (at >= in.size())
			throw std::runtime_error("terragen: a kept lattice page ends early");
		const uint8_t b = (uint8_t)in[at++];
		v |= (uint64_t)(b & 0x7f) << shift;
		if (!(b & 0x80))
			return v;
	}
	throw std::runtime_error("terragen: a kept lattice page is malformed");
}
int64_t getSigned(const std::string &in, size_t &at)
{
	const uint64_t v = get(in, at);
	return (int64_t)(v >> 1) ^ -(int64_t)(v & 1);
}

// each node's three from the last node's (neighbours are near)
std::string encode(const Streams::Page &page)
{
	std::string out;
	put(out, PAGE_FORMAT);
	putSigned(out, page.i0), putSigned(out, page.j0), put(out, (uint64_t)page.w), put(out, (uint64_t)page.h);
	int64_t top = 0, land = 0, lowest = 0;
	for (const Streams::Page::Node &n : page.nodes) {
		putSigned(out, n.top - top), putSigned(out, n.c.land - land), putSigned(out, n.c.lowest - lowest);
		top = n.top, land = n.c.land, lowest = n.c.lowest;
	}
	return out;
}

std::shared_ptr<Streams::Page> decode(const std::string &bytes)
{
	size_t at = 0;
	if (get(bytes, at) != PAGE_FORMAT)
		throw std::runtime_error("terragen: a kept lattice page of another format");
	auto page = std::make_shared<Streams::Page>();
	page->i0 = getSigned(bytes, at), page->j0 = getSigned(bytes, at);
	page->w = (int64_t)get(bytes, at), page->h = (int64_t)get(bytes, at);
	if (page->w <= 0 || page->h <= 0 || page->w > Streams::Page::PAGE || page->h > Streams::Page::PAGE)
		throw std::runtime_error("terragen: a kept lattice page of the wrong size");
	page->nodes.resize((size_t)(page->w * page->h));
	int64_t top = 0, land = 0, lowest = 0;
	for (Streams::Page::Node &n : page->nodes) {
		top += getSigned(bytes, at), land += getSigned(bytes, at), lowest += getSigned(bytes, at);
		n.top = top, n.c.land = land, n.c.lowest = lowest;
	}
	if (at != bytes.size())
		throw std::runtime_error("terragen: a kept lattice page runs on past its end");
	return page;
}

} // namespace

} // namespace terragen
