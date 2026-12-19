// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/trace/trace.h"
#include "src/client/views/game/far/tiles/tilecache.h"
#include "src/engine/build/define/species/species.h"
#include <cstdio>
#include "src/client/views/game/far/land/horizon.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/network/networkpacket.h"
#include "src/engine/platform/base/serialization.h"
#include "src/engine/platform/system/log.h"
#include <cstring>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <mutex>
#include <vector>
#include <fstream>
#include <random>
#include <sstream>

namespace fs = std::filesystem;

namespace far {

// A kept tile's file: this, then its cells, zstd. Changed with the layout
// below (the sources' hash changes with it anyway: this guards a stray file)
static const char MAGIC[4] = { 'T', 'F', 'T', '7' }; // 7: its canopy, voxels or a shade (canopy.h); 6: its trees painted (their chance, crowns' area, leaves); 5: its plants' colours exact (4: all voxels, no runs; 3: voxels in the finer levels)

static uint64_t fnv(std::string_view bytes, uint64_t h = 1469598103934665603ull)
{
	for (unsigned char c : bytes)
		h = (h ^ c) * 1099511628211ull;
	return h;
}

// written since the last sweep, by every cache of the process (the first
// save sweeps: what earlier runs left)
static std::atomic<uintmax_t> g_written{ TileCache::SWEEP_EVERY };
static std::mutex g_sweeping;

static std::string hex(uint64_t v)
{
	char buf[17];
	std::snprintf(buf, sizeof buf, "%016llx", (unsigned long long)v);
	return buf;
}

TileCache::TileCache(const Opts &o) :
	m_cap(o.cap), m_hold(o.hold)
{
	const Horizon &horizon = o.horizon;
	const planet::Atlas &atlas = o.atlas;
	const int body = o.body;
	const fs::path base = fs::path(o.root) / "far";
	const std::string sources = "f" + std::to_string(FAR_FORMAT) + "-" + std::string(FAR_SOURCES).substr(0, 16);
	// what decides the tiles besides the sources: the horizon as it's sent,
	// its tuning (a lab's), and where the body lies on the atlas
	NetworkPacket pkt(0, 0, 0);
	write(pkt, horizon);
	pkt.seek(0); // (one offset for writing and reading: back to the start to read it all)
	const uint64_t world = fnv(atlas.body(body).code() + "/" + std::to_string(body) + horizon.tuned(), fnv(pkt.getRemainingNoCopy()));
	m_base = base.string();
	m_dir = (base / sources / hex(world)).string();
	fs::create_directories(m_dir);
	const fs::path plants = fs::path(o.root) / "far-plants";
	// (its plants' shapes by their ids, which are the world's species': a species changed under its id is new shapes)
	m_plants = (plants / sources / hex(fnv(atlas.body(body).code(), fnv(species::text(*horizon.species))))).string();
	fs::create_directories(m_plants);
	TF_ZONE("Far view: old builds' tiles removed");
	// (another build's tiles are another generation's: never read again)
	for (const fs::path &kept : { base, plants })
		for (const fs::directory_entry &e : fs::directory_iterator(kept))
			if (e.path().filename().string() != sources)
				fs::remove_all(e.path());
}

std::string TileCache::path(const TileKey &key) const
{
	return m_dir + "/" + std::to_string(key.level) + "_" + std::to_string(key.face) + "_" + std::to_string(key.x) + "_" +
			std::to_string(key.z) + ".tile";
}

// (the machine's own byte order: a cache, never moved between machines)
template <typename T>
static void put(std::string &out, T v)
{
	out.append((const char *)&v, sizeof v);
}

template <typename T>
static T get(const std::string &in, size_t &at)
{
	if (at + sizeof(T) > in.size())
		throw SerializationError("far tile cache: a kept tile ends early");
	T v;
	std::memcpy(&v, in.data() + at, sizeof v);
	at += sizeof v;
	return v;
}

static void putNode(std::string &out, const MapNode &n)
{
	put<u16>(out, n.param0);
	put<u8>(out, n.param1);
	put<u8>(out, n.param2);
}

static MapNode getNode(const std::string &in, size_t &at)
{
	const u16 c = get<u16>(in, at);
	const u8 p1 = get<u8>(in, at), p2 = get<u8>(in, at);
	return MapNode(c, p1, p2);
}

namespace {

// A kept tile's key from its file's name, <level>_<face>_<x>_<z>.tile (TileCache::path); anything else isn't one
std::optional<TileKey> keyOf(const std::string &name)
{
	TileKey key{ 0, 0, 0, 0 };
	char tail[8] = {};
	if (std::sscanf(name.c_str(), "%d_%d_%d_%d%7s", &key.level, &key.face, &key.x, &key.z, tail) == 5 && std::string(tail) == ".tile")
		return key;
	return std::nullopt;
}

} // namespace

std::vector<TileKey> TileCache::kept() const
{
	std::vector<TileKey> out;
	std::error_code error;
	for (const fs::directory_entry &entry : fs::directory_iterator(m_dir, error))
		if (const std::optional<TileKey> key = keyOf(entry.path().filename().string()))
			out.push_back(*key);
	if (error && error != std::errc::no_such_file_or_directory)
		throw BaseException("far tile cache: can't list " + m_dir + ": " + error.message());
	return out;
}

std::optional<Tile> TileCache::load(const TileKey &key) const
{
	const std::string file_path = path(key);
	std::ifstream file(file_path, std::ios::binary);
	if (!file)
		return std::nullopt;
	// used now: the sweep lets the least recently used go (a failure's a
	// tile swept meanwhile, still read whole from the open file)
	std::error_code ignored;
	fs::last_write_time(file_path, fs::file_time_type::clock::now(), ignored);
	char magic[4];
	if (!file.read(magic, 4) || std::memcmp(magic, MAGIC, 4) != 0)
		return std::nullopt; // (another layout's: built again, and written over)
	std::ostringstream raw;
	decompressZstd(file, raw);
	const std::string in = raw.str();
	size_t at = 0;
	Tile t;
	t.key = key;
	t.cells.resize((size_t)(TILE + 2) * (TILE + 2));
	for (Cell &c : t.cells) {
		c.space = get<u8>(in, at) != 0;
		c.ground = get<s32>(in, at);
		c.rise = get<s8>(in, at);
		c.top = getNode(in, at);
		c.top_end = get<s32>(in, at);
		c.filler_end = get<s32>(in, at);
		c.filler = getNode(in, at);
		c.rock = getNode(in, at);
		c.water = get<s32>(in, at);
		c.liquid = getNode(in, at);
		c.undergrowth = get<u32>(in, at);
		c.undergrowth_share = get<u8>(in, at);
		c.canopy_share = get<u8>(in, at);
		c.leaf = get<u32>(in, at);
	}
	t.plants.resize(get<u32>(in, at));
	for (PlantVoxel &v : t.plants) {
		v.i = get<s16>(in, at);
		v.j = get<s16>(in, at);
		v.y = get<s32>(in, at);
		v.colour = get<u32>(in, at);
		const u8 of = get<u8>(in, at);
		if (of > (u8)PlantVoxel::Of::Under)
			throw SerializationError("far tile cache: a plant voxel of no kind");
		v.of = (PlantVoxel::Of)of;
	}
	if (at != in.size())
		throw SerializationError("far tile cache: a kept tile runs on past its cells");
	return t;
}

void TileCache::save(const Tile &tile) const
{
	std::string out;
	out.reserve(tile.cells.size() * 48);
	for (const Cell &c : tile.cells) {
		put<u8>(out, c.space);
		put<s32>(out, c.ground);
		put<s8>(out, c.rise);
		putNode(out, c.top);
		put<s32>(out, c.top_end);
		put<s32>(out, c.filler_end);
		putNode(out, c.filler);
		putNode(out, c.rock);
		put<s32>(out, c.water);
		putNode(out, c.liquid);
		put<u32>(out, c.undergrowth);
		put<u8>(out, c.undergrowth_share);
		put<u8>(out, c.canopy_share);
		put<u32>(out, c.leaf);
	}
	put<u32>(out, (u32)tile.plants.size());
	for (const PlantVoxel &v : tile.plants) {
		put<s16>(out, v.i);
		put<s16>(out, v.j);
		put<s32>(out, v.y);
		put<u32>(out, v.colour);
		put<u8>(out, (u8)v.of);
	}
	// written whole under another name, then moved over: a reader never sees
	// half a tile, and two workers (or two processes) never share a file
	thread_local std::mt19937_64 random{ std::random_device{}() };
	const std::string to = path(tile.key), temporary = to + "." + hex(random()) + ".part";
	{
		std::ofstream file(temporary, std::ios::binary);
		file.write(MAGIC, 4);
		compressZstd(out, file);
		file.close();
		if (!file) {
			// (a cache never ends the session: the tile's built again another time)
			errorstream << "far tile cache: can't write " << temporary << std::endl;
			std::error_code gone;
			fs::remove(temporary, gone);
			return;
		}
	}
	std::error_code failed;
	const uintmax_t size = fs::file_size(temporary, failed);
	if (!failed)
		fs::rename(temporary, to, failed); // (Windows refuses while a reader has the old one open)
	if (failed) {
		errorstream << "far tile cache: can't keep " << to << ": " << failed.message() << std::endl;
		std::error_code gone;
		fs::remove(temporary, gone);
		return;
	}
	if ((g_written += size) >= SWEEP_EVERY)
		sweep();
}

void TileCache::sweep() const
{
	std::unique_lock<std::mutex> one(g_sweeping, std::try_to_lock);
	if (!one.owns_lock())
		return; // another worker's at it
	g_written = 0;
	struct Kept
	{
		fs::path path;
		fs::file_time_type used;
		uintmax_t bytes;
	};
	std::vector<Kept> all;
	uintmax_t total = 0;
	const auto stale = fs::file_time_type::clock::now() - std::chrono::hours(1);
	// (entries vanish as other processes sweep too: those errors are skipped)
	std::error_code e;
	for (fs::recursive_directory_iterator it(m_base, e), end; !e && it != end; it.increment(e)) {
		if (!it->is_regular_file(e))
			continue;
		const fs::path p = it->path();
		const fs::file_time_type used = it->last_write_time(e);
		if (e)
			continue;
		if (p.extension() == ".part") {
			if (used < stale)
				fs::remove(p, e); // a writer that died
			continue;
		}
		if (p.parent_path() == fs::path(m_dir)) {
			const std::optional<TileKey> key = keyOf(p.filename().string());
			if (key && key->level >= m_hold)
				continue; // (this world's coarse land: made once, kept)
		}
		const uintmax_t bytes = it->file_size(e);
		if (e)
			continue;
		all.push_back({ p, used, bytes });
		total += bytes;
	}
	if (total <= m_cap)
		return;
	// to nine tenths, so it isn't over again the next tile
	std::sort(all.begin(), all.end(), [](const Kept &a, const Kept &b) { return a.used < b.used; });
	for (const Kept &k : all) {
		if (total <= m_cap / 10 * 9)
			break;
		if (fs::remove(k.path, e))
			total -= k.bytes;
	}
}

} // namespace far
