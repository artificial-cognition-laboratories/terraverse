// Standalone terragen: what reading the land costs once the world's made (the
// per-place half, land/), stage by stage (base/stages.h), at the widths the game
// reads it at: 1 (blocks, the map generator), 8 to 4096 (far tiles, coarse to
// coarsest). `bun perf:land` runs it (apps/game/tests/checks/perf-land.sh):
//   apps/game/library/universe/worlds/gen/terra/terragen/tools/tool.sh /tmp/perf_land apps/game/library/universe/worlds/gen/terra/terragen/tools/perf_land.cpp
//   [THREADS=<n>] [SQUARES=<n>] [WIDTHS="1 8 64"] [KEEP=<dir>] [JSON=<file>] /tmp/perf_land <code>
// At each width a flight: SQUARES squares of 80 × 80 columns (a mapchunk's)
// along a line through the widest river on land, read on THREADS threads as
// the map generator does, first on a World of its own (nothing kept: a place
// flown to for the first time), then again (what a second look costs).
#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/grid.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
using namespace terragen;

namespace {

constexpr int SQUARE = 80; // columns a side: a mapchunk's

struct Machine
{
	std::string cpu;
	unsigned cores;
	double ram_gb;
};

struct Pass
{
	double wall = 0;  // seconds
	int64_t columns = 0;
	stages::Totals totals; // summed over the threads
};

Machine machine();
Place widestRiver(const World &world);
Pass fly(const World &world, const Place &centre, int64_t width, int squares, unsigned threads);
void print(int64_t width, const char *pass, const Pass &p);
std::string json(const Pass &p);
std::string quoted(const std::string &s);

} // namespace

int main(int argc, char **argv)
{
	if (argc < 2) {
		std::fprintf(stderr, "usage: [THREADS=<n>] [SQUARES=<n>] [WIDTHS=\"1 8\"] [KEEP=<dir>] [JSON=<file>] perf_land <code>\n");
		return 2;
	}
	const WorldCode code = WorldCode::decode(argv[1]);
	if (const char *keep = std::getenv("KEEP"))
		keepGridsIn(keep, "perf", "perf");
	const Machine m = machine();
	const unsigned threads = std::getenv("THREADS") ? (unsigned)std::stoi(std::getenv("THREADS")) : m.cores;
	const int squares = std::getenv("SQUARES") ? std::stoi(std::getenv("SQUARES")) : 8;
	std::vector<int64_t> widths = { 1, 8, 64, 512, 4096 };
	if (const char *w = std::getenv("WIDTHS")) {
		widths.clear();
		for (const char *p = w; *p;) {
			char *end;
			widths.push_back(std::strtoll(p, &end, 10));
			p = *end ? end + 1 : end;
		}
	}
	std::printf("machine: %s, %u cores, %.1f GB; %u threads, %d squares of %d² columns a width\n", m.cpu.c_str(), m.cores, m.ram_gb, threads,
			squares, SQUARE);

	auto t = std::chrono::steady_clock::now();
	Place centre;
	{
		const World world(code);
		centre = widestRiver(world);
	}
	std::printf("world made in %.2f s (as the game makes it, %s)\n",
			std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(), std::getenv("KEEP") ? "its grid kept" : "nothing kept");

	std::string line = "{\"code\":" + quoted(code.text) + ",\"cpu\":" + quoted(m.cpu) + ",\"cores\":" + std::to_string(m.cores) +
			",\"ram_gb\":" + std::to_string(m.ram_gb) + ",\"threads\":" + std::to_string(threads) + ",\"squares\":" + std::to_string(squares) +
			",\"widths\":[";
	for (size_t k = 0; k < widths.size(); k++) {
		// (a World of its own: what's kept from another width's reads isn't this one's)
		const World world(code);
		const Pass cold = fly(world, centre, widths[k], squares, threads);
		const Pass warm = fly(world, centre, widths[k], squares, threads);
		print(widths[k], "first", cold);
		print(widths[k], "again", warm);
		line += (k ? "," : "") + std::string("{\"width\":") + std::to_string(widths[k]) + ",\"cold\":" + json(cold) + ",\"warm\":" + json(warm) + "}";
	}
	line += "]}";
	if (const char *path = std::getenv("JSON")) {
		FILE *f = std::fopen(path, "a");
		if (!f) {
			std::fprintf(stderr, "perf_land: can't append to %s\n", path);
			return 1;
		}
		std::fprintf(f, "%s\n", line.c_str());
		std::fclose(f);
	}
	return 0;
}

namespace {

Machine machine()
{
	Machine m{ "unknown", std::max(1u, std::thread::hardware_concurrency()), 0 };
	std::ifstream cpu("/proc/cpuinfo");
	for (std::string l; std::getline(cpu, l);)
		if (l.rfind("model name", 0) == 0) {
			m.cpu = l.substr(l.find(':') + 2);
			break;
		}
	std::ifstream mem("/proc/meminfo");
	for (std::string l; std::getline(mem, l);)
		if (l.rfind("MemTotal:", 0) == 0) {
			m.ram_gb = std::stod(l.substr(9)) / (1024.0 * 1024.0);
			break;
		}
	return m;
}

// A place with everything in it: land, a river, a coast near (as lazy.cpp finds it)
Place widestRiver(const World &world)
{
	Place centre = map::place(HALF, HALF);
	int64_t widest = -1;
	const World::Coarse rough(world, 4096);
	for (int j = 20; j < 100; j++)
		for (int i = 0; i < 240; i++) {
			const Place at = map::place(ratio(2 * i + 1, 480), ratio(2 * j + 1, 240));
			const Ground g = world.ground(at, world.sunlight(at, std::nullopt));
			if (g.terrain > 0 && g.river_width > widest && g.river_dist <= g.river_width) {
				widest = g.river_width;
				centre = at;
			}
		}
	return centre;
}

Pass fly(const World &world, const Place &centre, int64_t width, int squares, unsigned threads)
{
	const double round = 2 * M_PI * (double)world.radius() / ONE; // blocks round
	const fix cu = map::u(centre), cv = map::v(centre);
	// the squares one after another along the way east, the first round the river
	const auto at = [&](int square, int i, int j) {
		const double x = (double)(square * SQUARE + i - SQUARE / 2) * width, y = (double)(j - SQUARE / 2) * width;
		const fix u = cu + (fix)(x / round * ONE), v = cv + (fix)(y / (round / 2) * ONE);
		return map::place(u & (ONE - 1), std::clamp<fix>(v, 0, ONE - 1));
	};
	std::atomic<int> next{ 0 };
	std::vector<stages::Totals> totals(threads);
	std::vector<std::thread> pool;
	const auto started = std::chrono::steady_clock::now();
	for (unsigned k = 0; k < threads; k++)
		pool.emplace_back([&, k] {
			const World::Coarse coarse(world, width);
			stages::start();
			for (int s; (s = next++) < squares;)
				for (int j = 0; j < SQUARE; j++)
					for (int i = 0; i < SQUARE; i++) {
						const Place p = at(s, i, j);
						const Ground g = world.ground(p, world.sunlight(p, std::nullopt));
						const Strata st = world.strata(p, g);
						world.soil(p, g, st);
					}
			totals[k] = stages::stop();
		});
	for (std::thread &t : pool)
		t.join();
	Pass out;
	out.wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
	out.columns = (int64_t)squares * SQUARE * SQUARE;
	for (const stages::Totals &t : totals)
		for (size_t s = 0; s < (size_t)stages::Stage::Count; s++) {
			out.totals.ns[s] += t.ns[s];
			out.totals.calls[s] += t.calls[s];
			if (s < (size_t)stages::Count::Count)
				out.totals.counts[s] += t.counts[s];
		}
	return out;
}

void print(int64_t width, const char *pass, const Pass &p)
{
	uint64_t all = 0;
	for (uint64_t ns : p.totals.ns)
		all += ns;
	const double us = all / 1e3 / (double)p.columns;
	std::printf("width %5lld %s: %7.2f µs a column (thread time), %9.0f columns/s, %6.1f mapchunks/s\n", (long long)width, pass, us,
			p.columns / p.wall, p.columns / p.wall / (SQUARE * SQUARE));
	std::vector<size_t> order((size_t)stages::Stage::Count);
	for (size_t s = 0; s < order.size(); s++)
		order[s] = s;
	std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return p.totals.ns[a] > p.totals.ns[b]; });
	std::printf("   ");
	for (size_t s : order)
		if (p.totals.ns[s] * 100 >= all) // (what's at least 1%)
			std::printf(" %s %.0f%% (%.1f µs)", stages::NAMES[s], 100.0 * p.totals.ns[s] / all, p.totals.ns[s] / 1e3 / p.columns);
	const uint64_t idx = p.totals.counts[(size_t)stages::Count::IndexLookups], heads = p.totals.counts[(size_t)stages::Count::HeadLookups];
	const uint64_t built = p.totals.calls[(size_t)stages::Stage::StreamsIndex], grown = p.totals.calls[(size_t)stages::Stage::StreamsGrow];
	std::printf("\n    streams: %llu regions built of %llu fetched, %llu branches grown of %llu\n", (unsigned long long)built,
			(unsigned long long)idx, (unsigned long long)grown, (unsigned long long)heads);
}

std::string json(const Pass &p)
{
	std::string out = "{\"wall_s\":" + std::to_string(p.wall) + ",\"columns\":" + std::to_string(p.columns) + ",\"stages\":{";
	for (size_t s = 0; s < (size_t)stages::Stage::Count; s++)
		out += (s ? "," : "") + quoted(stages::NAMES[s]) + ":{\"ns\":" + std::to_string(p.totals.ns[s]) + ",\"calls\":" + std::to_string(p.totals.calls[s]) + "}";
	out += "},\"counts\":{";
	for (size_t c = 0; c < (size_t)stages::Count::Count; c++)
		out += (c ? "," : "") + quoted(stages::COUNT_NAMES[c]) + ":" + std::to_string(p.totals.counts[c]);
	return out + "}}";
}

std::string quoted(const std::string &s)
{
	std::string out = "\"";
	for (char c : s)
		out += c == '"' || c == '\\' ? std::string("\\") + c : std::string(1, c);
	return out + "\"";
}

} // namespace
