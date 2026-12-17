// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/grid.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <functional>
#include <mutex>
#include <optional>
#include <random>
#include <stdexcept>
#include <thread>
#include <type_traits>

/*
	Built grids on disk. A grid is seconds of plates and rivers and a few MB
	of plain numbers, so a kept one is simply its fields in order. A file is
	moved into place whole, and named for its build and code; one that's
	there and doesn't read back is a fault, not a miss.
*/
namespace terragen {

namespace fs = std::filesystem;

namespace {

constexpr size_t GRID_SIZE = 1376;
// what the files kept besides grids hold (river levels, atlas extents): bumped with their layout
constexpr int KEPT_FORMAT = 1;

std::mutex g_lock;
std::string g_dir, g_build, g_grid_build;
bool g_land = false; // the land kept too (loadKept)

struct Writer
{
	std::ostream &out;
	void raw(const void *p, size_t n) { out.write(static_cast<const char *>(p), (std::streamsize)n); }
};

struct Reader
{
	std::istream &in;
	void raw(void *p, size_t n)
	{
		in.read(static_cast<char *>(p), (std::streamsize)n);
		if (!in)
			throw std::runtime_error("terragen: a kept grid ends early");
	}
};

template <typename T>
void field(Writer &io, const T &v)
{
	static_assert(std::is_trivially_copyable_v<T>);
	io.raw(&v, sizeof v);
}
template <typename T>
void field(Reader &io, T &v)
{
	static_assert(std::is_trivially_copyable_v<T>);
	io.raw(&v, sizeof v);
}
template <typename T>
void field(Writer &io, const std::vector<T> &v)
{
	static_assert(std::is_trivially_copyable_v<T>);
	const uint64_t n = v.size();
	field(io, n);
	io.raw(v.data(), n * sizeof(T));
}
template <typename T>
void field(Reader &io, std::vector<T> &v)
{
	static_assert(std::is_trivially_copyable_v<T>);
	uint64_t n;
	field(io, n);
	v.resize(n);
	io.raw(v.data(), n * sizeof(T));
}

// Every field of a Grid: a new one that isn't listed comes back empty, and
// the size check below stops the build until it's looked at.
template <typename IO, typename G>
void fields(IO &io, G &g)
{
	static_assert(sizeof(Grid) == GRID_SIZE, "Grid changed: list the new field here, then set GRID_SIZE");
	field(io, g.sea_offset); field(io, g.base); field(io, g.eroded); field(io, g.worn); field(io, g.sediment);
	field(io, g.placer); field(io, g.to_deep); field(io, g.uplifted); field(io, g.hollows); field(io, g.filled); field(io, g.pan);
	field(io, g.receiver); field(io, g.drained); field(io, g.runoff); field(io, g.discharge); field(io, g.lake); field(io, g.lake_level);
	field(io, g.rain_season[0]); field(io, g.rain_season[1]); field(io, g.sea_heat); field(io, g.wind[0]); field(io, g.wind[1]); field(io, g.wind[2]); field(io, g.surf); field(io, g.heat);
	field(io, g.heat_gain); field(io, g.ice); field(io, g.fertility); field(io, g.river_threshold);
	field(io, g.stream_threshold);
	auto &t = g.tectonics;
	field(io, t.plates); field(io, t.plate); field(io, t.boundary); field(io, t.distance); field(io, t.side);
	field(io, t.belt); field(io, t.relief); field(io, t.formed); field(io, t.age); field(io, t.fold);
	field(io, t.plateau); field(io, t.oldness); field(io, t.front); field(io, t.stable); field(io, t.past);
	field(io, g.history); field(io, g.setting); field(io, g.province); field(io, g.volcanoes); field(io, g.rise); field(io, g.canyons);
	field(io, g.volcano_start); field(io, g.volcano_list); field(io, g.craters); field(io, g.crater_stamp);
	field(io, g.crater_young); field(io, g.crater_start); field(io, g.crater_list); field(io, g.crater_from);
	field(io, g.mare); field(io, g.mare_level); field(io, g.titanium); field(io, g.thin);
}

// (a grid by what grids are built from; anything else by the whole build)
fs::path fileOf(const std::string &code, const char *kind = ".grid")
{
	const std::string &build = std::string(kind) == ".grid" ? g_grid_build : g_build;
	return fs::path(g_dir) / (build + "-" + std::to_string(std::hash<std::string>{}(code)) + kind);
}

// A file named for `key`, its fields written whole and moved into place
template <typename Write>
void keep(const std::string &key, const char *kind, const Write &write)
{
	const fs::path file = fileOf(key, kind);
	fs::path part = file;
	// (named for this writer alone: processes share the directory, and a
	// thread's id can be another process's too)
	static const unsigned process = std::random_device{}();
	part += "." + std::to_string(process) + "." + std::to_string(std::hash<std::thread::id>{}(std::this_thread::get_id()));
	{
		std::ofstream out(part, std::ios::binary);
		Writer io{ out };
		const uint64_t n = key.size();
		field(io, n);
		io.raw(key.data(), n);
		write(io);
		if (!out)
			throw std::runtime_error(std::string("terragen: couldn't write a kept ") + kind + " to " + part.string());
	}
	std::error_code failed;
	fs::rename(part, file, failed);
	if (!failed)
		return;
	std::error_code gone;
	fs::remove(part, gone);
	// Windows refuses while another has the file open: it's kept already then, and the same
	if (!fs::exists(file))
		throw std::runtime_error("terragen: couldn't keep " + file.string() + ": " + failed.message());
}

// The file for `key`, open after its name, or none (not kept, or another key with its hash)
std::optional<std::ifstream> kept(const std::string &key, const char *kind)
{
	std::ifstream in(fileOf(key, kind), std::ios::binary);
	if (!in)
		return std::nullopt;
	Reader io{ in };
	uint64_t n;
	field(io, n);
	std::string named(n, 0);
	io.raw(named.data(), n);
	if (named != key)
		return std::nullopt; // another key with this hash: it's made again, and takes the file
	return in;
}

// Another build's kept file or folder gone. Every process starting after a
// build clears the same ones at once, so an entry can vanish under remove_all:
// that's another doing the same work, and it goes again until it's gone.
void sweep(const fs::path &path)
{
	for (;;) {
		std::error_code failed;
		fs::remove_all(path, failed);
		if (!failed || !fs::exists(path))
			return;
		if (failed != std::errc::no_such_file_or_directory)
			throw fs::filesystem_error("terragen: couldn't clear another build's kept land", path, failed);
	}
}

} // namespace

void keepGridsIn(const std::string &dir, const std::string &build, const std::string &grid_build, Keep keep)
{
	std::lock_guard<std::mutex> hold(g_lock);
	g_dir = dir;
	g_land = keep == Keep::Land;
	// (a release's builds are "stable", so a kept file's layout is in its name too: a grid's size, the rest's format)
	g_build = build + "." + std::to_string(KEPT_FORMAT);
	g_grid_build = "g" + grid_build + "." + std::to_string(GRID_SIZE); // (never a build's name)
	fs::create_directories(dir);
	for (const fs::directory_entry &e : fs::directory_iterator(dir)) {
		const std::string name = e.path().filename().string();
		if (name.rfind(g_build + "-", 0) != 0 && name.rfind(g_grid_build + "-", 0) != 0)
			sweep(e.path()); // another build's (a dev tree makes one per compile; a code's kept folder too)
	}
}

std::shared_ptr<const Grid> loadGrid(const std::string &code)
{
	std::lock_guard<std::mutex> hold(g_lock);
	if (g_dir.empty())
		return nullptr;
	std::optional<std::ifstream> in = kept(code, ".grid");
	if (!in)
		return nullptr;
	Reader io{ *in };
	auto g = std::make_shared<Grid>();
	fields(io, *g);
	return g;
}

void saveGrid(const std::string &code, const Grid &grid)
{
	std::lock_guard<std::mutex> hold(g_lock);
	if (g_dir.empty())
		return;
	keep(code, ".grid", [&](Writer &io) { fields(io, grid); });
}

std::optional<std::vector<int64_t>> loadAtlasExtents(const std::string &code)
{
	std::lock_guard<std::mutex> hold(g_lock);
	if (g_dir.empty())
		return std::nullopt;
	std::optional<std::ifstream> in = kept(code, ".atlas");
	if (!in)
		return std::nullopt;
	Reader io{ *in };
	std::vector<int64_t> extents;
	field(io, extents);
	return extents;
}

void saveAtlasExtents(const std::string &code, const std::vector<int64_t> &extents)
{
	std::lock_guard<std::mutex> hold(g_lock);
	if (g_dir.empty())
		return;
	keep(code, ".atlas", [&](Writer &io) { field(io, extents); });
}

namespace {

// A code's kept folder, and what a kept blob begins with (the code and its name: another code with its hash, or a
// stray file, is made again over it)
fs::path keptFolder(const std::string &code)
{
	std::lock_guard<std::mutex> hold(g_lock);
	return g_dir.empty() || !g_land ? fs::path() : fs::path(g_dir) / (g_build + "-" + std::to_string(std::hash<std::string>{}(code)) + ".kept");
}
std::string keptHeader(const std::string &code, const std::string &name) { return "TFK1 " + code + " " + name + "\n"; }

} // namespace

std::optional<std::string> loadKept(const std::string &code, const std::string &name)
{
	const fs::path folder = keptFolder(code);
	if (folder.empty())
		return std::nullopt;
	std::ifstream in(folder / name, std::ios::binary);
	if (!in)
		return std::nullopt;
	std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	const std::string header = keptHeader(code, name);
	if (all.compare(0, header.size(), header) != 0)
		return std::nullopt;
	return all.substr(header.size());
}

bool keptExists(const std::string &code, const std::string &name)
{
	const fs::path folder = keptFolder(code);
	std::error_code e;
	return !folder.empty() && fs::exists(folder / name, e);
}

void saveKept(const std::string &code, const std::string &name, const std::string &bytes)
{
	const fs::path folder = keptFolder(code);
	if (folder.empty())
		return;
	const fs::path file = folder / name;
	fs::create_directories(file.parent_path());
	fs::path part = file;
	static const unsigned process = std::random_device{}();
	part += "." + std::to_string(process) + "." + std::to_string(std::hash<std::thread::id>{}(std::this_thread::get_id()));
	{
		std::ofstream out(part, std::ios::binary);
		const std::string header = keptHeader(code, name);
		out.write(header.data(), (std::streamsize)header.size());
		out.write(bytes.data(), (std::streamsize)bytes.size());
		if (!out)
			throw std::runtime_error("terragen: couldn't write a kept " + name + " to " + part.string());
	}
	std::error_code failed;
	fs::rename(part, file, failed);
	if (!failed)
		return;
	std::error_code gone;
	fs::remove(part, gone);
	// (Windows refuses while another has it open: it's kept already then, and the same)
	if (!fs::exists(file))
		throw std::runtime_error("terragen: couldn't keep " + file.string() + ": " + failed.message());
}

} // namespace terragen
