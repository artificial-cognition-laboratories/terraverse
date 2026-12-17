// Sprint 141, phase 2: the region test. What a column's streams cost read from
// a list its tile was handed (a region's), against the kept cache read() searches;
// and what a region costs to build, how big it is, and how far past its edge
// the branches its columns read start. The same maths both ways: every column
// must come out the same.
//   apps/game/library/universe/worlds/gen/terra/terragen/tools/tool.sh /tmp/regiontest apps/game/library/universe/worlds/gen/terra/terragen/tools/regiontest.cpp
//   [KEEP=<dir>] [SIZES="512 1024 2048"] /tmp/regiontest <code>
#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/relief/amplify.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/streams/streams_detail.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unordered_set>
#include <vector>
using namespace terragen;

namespace {

using Clock = std::chrono::steady_clock;
double since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }

constexpr int CHUNK = 80, TILE = 16, LATTICE = 8;

Place widestRiver(const World &world);

} // namespace

int main(int argc, char **argv)
{
	if (argc < 2) {
		std::fprintf(stderr, "usage: [KEEP=<dir>] [SIZES=\"512 1024\"] regiontest <code>\n");
		return 2;
	}
	const WorldCode code = WorldCode::decode(argv[1]);
	if (const char *keep = std::getenv("KEEP"))
		keepGridsIn(keep, "perf", "perf");
	std::vector<int> sizes = { 512, 1024, 2048 };
	if (const char *s = std::getenv("SIZES")) {
		sizes.clear();
		for (const char *p = s; *p;) {
			char *end;
			sizes.push_back((int)std::strtol(p, &end, 10));
			p = *end ? end + 1 : end;
		}
	}
	Place centre;
	{
		const World w(code);
		centre = widestRiver(w);
	}
	for (const int size : sizes) {
		// a world of its own: nothing grown before
		const World world(code);
		const Streams &streams = *world.streams();
		const Amplifier amp(Amplifier::Opts{ /* grid */ world.grid(), /* radius */ world.radius() >> FRAC, /* cell_blocks */ world.cellBlocks(),
			/* height */ heightScale(code), /* metre */ world.metre(), /* seed */ code.seed_hash, /* tuning */ code.tuning->gullies });
		const int64_t H = heightScale(code);
		const double round = 2 * M_PI * (double)world.radius() / ONE;
		const fix cu = map::u(centre), cv = map::v(centre);
		// blocks east and south of the region's middle (the chunk's at its middle)
		const auto at = [&](double x, double y) {
			return map::place((cu + (fix)(x / round * ONE)) & (ONE - 1), std::clamp<fix>(cv + (fix)(y / (round / 2) * ONE), 0, ONE - 1));
		};
		const auto toV = [&](const Place &p) {
			return Streams::V{ (int64_t)p.x * (world.radius() >> FRAC) >> (PLACE_FRAC - streams::SUB), (int64_t)p.y * (world.radius() >> FRAC) >> (PLACE_FRAC - streams::SUB),
				(int64_t)p.z * (world.radius() >> FRAC) >> (PLACE_FRAC - streams::SUB) };
		};

		// build: every branch the region's columns can read, gathered on a lattice
		// (growing them as it goes), on one thread
		auto t = Clock::now();
		std::unordered_set<const Streams::Branch *> all;
		std::vector<std::unordered_set<const Streams::Branch *>> by_level;
		for (int y = -size / 2; y <= size / 2; y += LATTICE)
			for (int x = -size / 2; x <= size / 2; x += LATTICE) {
				const Streams::Lists l = streams.gather(at(x, y));
				by_level.resize(std::max(by_level.size(), l.size()));
				for (size_t m = 0; m < l.size(); m++)
					for (const Streams::Branch *b : l[m]) {
						all.insert(b);
						by_level[m].insert(b);
					}
			}
		const double build = since(t);
		// how big, and how far past the region's edge the branches start (their node)
		size_t points = 0;
		double past = 0;
		std::vector<double> past_at(by_level.size(), 0);
		for (const Streams::Branch *b : all) {
			points += b->pts.size();
			const Streams::V &n = b->pts.front();
			const Streams::V c = toV(at(0, 0));
			const double dx = std::abs((double)(n.x - c.x)), dy = std::abs((double)(n.y - c.y)), dz = std::abs((double)(n.z - c.z));
			const double d = std::sqrt(dx * dx + dy * dy + dz * dz) / (1 << streams::SUB);
			past = std::max(past, d - size / 2.0 * std::sqrt(2.0));
			past_at[(size_t)b->level] = std::max(past_at[(size_t)b->level], d - size / 2.0 * std::sqrt(2.0));
		}
		const double bytes = points * (sizeof(Streams::V) + 2 * sizeof(int64_t)) + all.size() * sizeof(Streams::Branch);

		// binning: each tile's branches, of each level, that can reach a column in it
		t = Clock::now();
		const int tiles = CHUNK / TILE;
		std::vector<Streams::Lists> lists((size_t)tiles * tiles);
		for (int ty = 0; ty < tiles; ty++)
			for (int tx = 0; tx < tiles; tx++) {
				const double x = -CHUNK / 2 + tx * TILE + TILE / 2.0, y = -CHUNK / 2 + ty * TILE + TILE / 2.0;
				const Streams::V mid = toV(at(x, y));
				Streams::Lists &l = lists[(size_t)ty * tiles + tx];
				l.resize(by_level.size());
				for (size_t m = 0; m < by_level.size(); m++) {
					const int64_t S = streams.spacing((int)m) << FRAC;
					for (const Streams::Branch *b : by_level[m])
						// (as carve() tests it, from the tile's middle: its half-diagonal more)
						if (b->within(mid, S + b->widest / 2 + ((int64_t)TILE << FRAC)))
							l[m].push_back(b);
				}
			}
		const double binning = since(t);

		// the chunk at the region's middle, read both ways (warm: built above)
		std::vector<Streams::Read> kept(CHUNK * CHUNK), handed(CHUNK * CHUNK);
		std::vector<Place> places(CHUNK * CHUNK);
		std::vector<int64_t> above(CHUNK * CHUNK);
		for (int j = 0; j < CHUNK; j++)
			for (int i = 0; i < CHUNK; i++) {
				places[j * CHUNK + i] = at(i - CHUNK / 2, j - CHUNK / 2);
				above[j * CHUNK + i] = (int64_t)amp.smooth(world.grid().eroded, places[j * CHUNK + i]) * H >> FRAC;
			}
		t = Clock::now();
		for (int k = 0; k < CHUNK * CHUNK; k++)
			kept[k] = streams.read(places[k], above[k]);
		const double read_kept = since(t);
		t = Clock::now();
		for (int j = 0; j < CHUNK; j++)
			for (int i = 0; i < CHUNK; i++)
				handed[j * CHUNK + i] = streams.readFrom(places[j * CHUNK + i], above[j * CHUNK + i], 0, lists[(size_t)(j / TILE) * tiles + i / TILE]);
		const double read_handed = since(t);
		// (timing only: levels below COARSE out of the lists, as if read from a raster)
		for (int coarse : { 1, 2, 3 }) {
			std::vector<Streams::Lists> fine = lists;
			for (Streams::Lists &l : fine)
				for (int m = 0; m < coarse && m < (int)l.size(); m++)
					l[(size_t)m].clear();
			t = Clock::now();
			for (int j = 0; j < CHUNK; j++)
				for (int i = 0; i < CHUNK; i++)
					streams.readFrom(places[j * CHUNK + i], above[j * CHUNK + i], 0, fine[(size_t)(j / TILE) * tiles + i / TILE]);
			std::printf("   without levels 0-%d: %.1f µs a column\n", coarse - 1, since(t) * 1e6 / (CHUNK * CHUNK));
		}
		int differ = 0;
		for (int k = 0; k < CHUNK * CHUNK; k++)
			differ += kept[k].land != handed[k].land || kept[k].level != handed[k].level || kept[k].bed != handed[k].bed || kept[k].width != handed[k].width;
		size_t listed = 0;
		std::vector<size_t> listed_at(by_level.size(), 0);
		for (const Streams::Lists &l : lists)
			for (size_t m = 0; m < l.size(); m++) {
				listed += l[m].size();
				listed_at[m] += l[m].size();
			}

		std::printf("region %4d²: built in %.2f s (%.1f µs a column of it), %zu branches, %.1f MB; branches start up to %.0f blocks past its edge\n",
				size, build, build * 1e6 / ((double)size * size), all.size(), bytes / 1e6, past);
		std::printf("   past its edge by level:");
		for (size_t m = 0; m < past_at.size(); m++)
			std::printf(" %zu: %.0f (%zu branches)", m, past_at[m], by_level[m].size());
		std::printf("\n   binned in %.3f s; a tile's list: %.0f branches (by level:", binning, (double)listed / lists.size());
		for (size_t m = 0; m < listed_at.size(); m++)
			std::printf(" %.0f", (double)listed_at[m] / lists.size());
		std::printf(")\n");
		std::printf("   the chunk's streams: kept %.1f µs a column, handed %.1f µs a column (%.1f×); %d of %d columns differ\n",
				read_kept * 1e6 / (CHUNK * CHUNK), read_handed * 1e6 / (CHUNK * CHUNK), read_kept / read_handed, differ, CHUNK * CHUNK);
	}
	return 0;
}

namespace {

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

} // namespace
