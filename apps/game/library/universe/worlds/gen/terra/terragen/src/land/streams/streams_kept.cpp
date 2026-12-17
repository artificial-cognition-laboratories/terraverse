// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A level's regions kept on disk (sprint 151): a region is what the world's code decides, so once grown it's kept
// beside the world's grid and read back by any later session or process, never grown again. Read back exactly as
// built (the land's the same to the bit: the RegionsKept test); a branch two regions share is read into each,
// and a read visiting it twice cuts and wets the land as once (every comparison in cut() is strict).
#include "library/universe/worlds/gen/terra/terragen/src/land/streams/streams.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/streams/streams_detail.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/grid.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/parallel.h"
#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include <algorithm>
#include <stdexcept>
#include <unordered_map>

namespace terragen {

using namespace streams;

namespace {

constexpr uint8_t FORMAT = 1; // bumped with the layout below

std::string nameOf(int level, int64_t ri, int64_t rj, int64_t rl);
std::string encode(const Streams::Region &region);
std::shared_ptr<Streams::Region> decode(const std::string &bytes, int level);

} // namespace

std::shared_ptr<const Streams::Region> Streams::made(int level, int64_t ri, int64_t rj, int64_t rl) const
{
	const std::string name = nameOf(level, ri, rj, rl);
	{
		const stages::Timer timer(stages::Stage::StreamsKept);
		if (const std::optional<std::string> bytes = loadKept(m_world.code().key(), name)) {
			std::shared_ptr<Region> region = decode(*bytes, level);
			region->counted();
			return region;
		}
	}
	std::shared_ptr<Region> region = build(level, ri, rj, rl);
	saveKept(m_world.code().key(), name, encode(*region));
	region->counted();
	return region;
}

namespace {

struct RegionAt
{
	int level;
	int64_t ri, rj, rl;
};
// every region of a level the planet's surface passes (its box within a lattice cube of the sphere)
std::vector<RegionAt> regionsOf(int level, int64_t spacing, int64_t radius);

} // namespace

void Streams::bake(int upto, const std::function<void()> &done) const
{
	std::vector<RegionAt> all;
	for (int level = 1; level <= std::min(upto, levels()); level++)
		for (const RegionAt &r : regionsOf(level, m_spacing[(size_t)level], m_radius))
			all.push_back(r);
	terragen::parallelFor((int32_t)all.size(), [&](int32_t k) {
		const RegionAt &r = all[(size_t)k];
		fetch(r.level, r.ri, r.rj, r.rl);
		done();
	});
}

size_t Streams::regions(int upto) const
{
	size_t n = 0;
	for (int level = 1; level <= std::min(upto, levels()); level++)
		n += regionsOf(level, m_spacing[(size_t)level], m_radius).size();
	return n;
}

bool Streams::keptRegion(int level, int64_t ri, int64_t rj, int64_t rl) const
{
	return keptExists(m_world.code().key(), nameOf(level, ri, rj, rl));
}

namespace {

std::vector<RegionAt> regionsOf(int level, int64_t spacing, int64_t radius)
{
	// (a region is BLOCK·REGION cubes a side, each `spacing` blocks: in SUB-bit units as the lattice's)
	const int64_t S = spacing << SUB, side = S * BLOCK * REGION;
	const __int128 R = (__int128)radius << SUB, inner = R - S, outer = R + S;
	const int64_t n = (int64_t)(outer / side) + 1;
	std::vector<RegionAt> out;
	for (int64_t ri = -n; ri <= n; ri++)
		for (int64_t rj = -n; rj <= n; rj++)
			for (int64_t rl = -n; rl <= n; rl++) {
				// its box's nearest and farthest points from the centre, against the shell the cubes on the ground fill
				__int128 near2 = 0, far2 = 0;
				for (const int64_t r : { ri, rj, rl }) {
					const __int128 lo = (__int128)r * side, hi = lo + side;
					const __int128 near = lo > 0 ? lo : hi < 0 ? -hi : 0, far = std::max(lo < 0 ? -lo : lo, hi < 0 ? -hi : hi);
					near2 += near * near;
					far2 += far * far;
				}
				if (near2 <= outer * outer && far2 >= inner * inner)
					out.push_back({ level, ri, rj, rl });
			}
	return out;
}

std::string nameOf(int level, int64_t ri, int64_t rj, int64_t rl)
{
	return "streams/" + std::to_string(level) + "/" + std::to_string(ri) + "_" + std::to_string(rj) + "_" + std::to_string(rl);
}

struct Out
{
	std::string bytes;
	void u(uint64_t v)
	{
		while (v >= 0x80) {
			bytes.push_back((char)(v | 0x80));
			v >>= 7;
		}
		bytes.push_back((char)v);
	}
	void s(int64_t v) { u(((uint64_t)v << 1) ^ (uint64_t)(v >> 63)); }
};

struct In
{
	const std::string &bytes;
	size_t at = 0;
	uint64_t u()
	{
		uint64_t v = 0;
		for (int shift = 0; shift < 64; shift += 7) {
			if (at >= bytes.size())
				throw std::runtime_error("terragen: a kept river region ends early");
			const uint8_t b = (uint8_t)bytes[at++];
			v |= (uint64_t)(b & 0x7f) << shift;
			if (!(b & 0x80))
				return v;
		}
		throw std::runtime_error("terragen: a kept river region is malformed");
	}
	int64_t s()
	{
		const uint64_t v = u();
		return (int64_t)(v >> 1) ^ -(int64_t)(v & 1);
	}
};

std::string encode(const Streams::Region &region)
{
	Out o;
	o.u(FORMAT);
	std::unordered_map<const Streams::Branch *, uint64_t> index;
	o.u(region.keep.size());
	for (const std::shared_ptr<const Streams::Branch> &b : region.keep) {
		index.emplace(b.get(), index.size());
		o.u(b->drawn);
		o.u(b->pts.size());
		int64_t x = 0, y = 0, z = 0, bed = 0, width = 0; // (each from the last: points along a line are near)
		for (size_t k = 0; k < b->pts.size(); k++) {
			o.s(b->pts[k].x - x), o.s(b->pts[k].y - y), o.s(b->pts[k].z - z);
			o.s(b->bed[k] - bed), o.s(b->width[k] - width);
			x = b->pts[k].x, y = b->pts[k].y, z = b->pts[k].z, bed = b->bed[k], width = b->width[k];
		}
	}
	// (the cubes in key order, so the same region is the same bytes; a cube's branches in their order: a read visits them so)
	std::vector<uint64_t> keys;
	keys.reserve(region.cubes.size());
	for (const auto &[key, in] : region.cubes)
		keys.push_back(key);
	std::sort(keys.begin(), keys.end());
	o.u(keys.size());
	for (const uint64_t key : keys) {
		const std::vector<const Streams::Branch *> &in = region.cubes.at(key);
		o.u(key);
		o.u(in.size());
		for (const Streams::Branch *b : in)
			o.u(index.at(b));
	}
	return std::move(o.bytes);
}

std::shared_ptr<Streams::Region> decode(const std::string &bytes, int level)
{
	In in{ bytes };
	if (in.u() != FORMAT)
		throw std::runtime_error("terragen: a kept river region of another format");
	auto out = std::make_shared<Streams::Region>();
	out->keep.resize(in.u());
	for (std::shared_ptr<const Streams::Branch> &kept : out->keep) {
		auto b = std::make_shared<Streams::Branch>();
		b->level = level;
		b->drawn = in.u() != 0;
		const size_t n = in.u();
		b->pts.resize(n);
		b->bed.resize(n);
		b->width.resize(n);
		int64_t x = 0, y = 0, z = 0, bed = 0, width = 0;
		for (size_t k = 0; k < n; k++) {
			x += in.s(), y += in.s(), z += in.s(), bed += in.s(), width += in.s();
			b->pts[k] = { x, y, z };
			b->bed[k] = bed;
			b->width[k] = width;
		}
		if (n == 0)
			throw std::runtime_error("terragen: a kept river branch with no points");
		b->bounds();
		kept = std::move(b);
	}
	const size_t cubes = in.u();
	out->cubes.reserve(cubes);
	for (size_t c = 0; c < cubes; c++) {
		std::vector<const Streams::Branch *> &list = out->cubes[in.u()];
		list.resize(in.u());
		for (const Streams::Branch *&b : list) {
			const uint64_t k = in.u();
			if (k >= out->keep.size())
				throw std::runtime_error("terragen: a kept river region names a branch it hasn't");
			b = out->keep[k].get();
		}
	}
	if (in.at != bytes.size())
		throw std::runtime_error("terragen: a kept river region runs on past its end");
	return out;
}

} // namespace

} // namespace terragen
