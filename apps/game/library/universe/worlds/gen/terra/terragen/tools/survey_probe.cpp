// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// How close a far tile's land comes read at a lattice of anchors and the cells between interpolated, against every
// cell read (sprint 149's survey, phase 0): a tile's 34² cells at each cell width, its anchors every STRIDE cells.
// Per width and stride: the anchors' cost against every cell's, and how far the interpolated land is from the read
// land (height, water, biome).
//   survey_probe <code> [tiles]     (WIDTHS="1 4 8 32", STRIDES="2 4 8")

#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include "library/universe/worlds/gen/terra/terragen/src/spec/map.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <sstream>
#include <vector>

using namespace terragen;

namespace {

constexpr int SIDE = 34; // a far tile's cells and its rim

std::vector<int> listOf(const char *env, const char *otherwise);
// a tile's places: SIDE² cells `width` blocks apart, round `centre`
std::vector<Place> tileAt(const World &world, const Place &centre, int64_t width);

struct Cell
{
	double top;   // blocks, the ground's (or the water's where it's over it)
	double ground;
	bool wet;
	Biome biome;
};

Cell cellOf(const Ground &g)
{
	const double ground = g.fine() / 16.0;
	const bool wet = g.kind != Water::None && g.water > g.terrain;
	return { wet ? (double)g.water + 1 : ground, ground, wet, g.column.biome };
}

double secondsOf(std::chrono::steady_clock::time_point since)
{
	return std::chrono::duration<double>(std::chrono::steady_clock::now() - since).count();
}

} // namespace

int main(int argc, char **argv)
{
	if (argc < 2) {
		std::fprintf(stderr, "survey_probe <code> [tiles]\n");
		return 1;
	}
	const World world(WorldCode::decode(argv[1]));
	const int tiles = argc > 2 ? std::atoi(argv[2]) : 24;
	const std::vector<int> widths = listOf("WIDTHS", "1 4 8 32"), strides = listOf("STRIDES", "2 4 8");
	// the tiles' middles: land, spread over the planet (a fixed walk, the same each run)
	std::vector<Place> centres;
	uint32_t h = 12345;
	while ((int)centres.size() < tiles) {
		h = h * 1664525u + 1013904223u;
		const fix u = (fix)(h >> 16), v = (fix)(ONE / 4 + (int64_t)((h * 2654435761u) >> 16) * (ONE / 2) / ONE);
		const Place at = map::place(u & (ONE - 1), v);
		const World::Coarse rough(world, 64);
		const Ground g = world.ground(at, world.sunlight(at, std::nullopt));
		if (g.terrain > 4)
			centres.push_back(at);
	}
	std::printf("survey probe: %s, %d tiles of %d² a width, on land\n", argv[1], tiles, SIDE);
	for (int width : widths) {
		const World::Coarse coarse(world, width);
		// every cell read: the truth, and its cost
		std::vector<std::vector<Place>> places;
		std::vector<std::vector<Ground>> read;
		for (const Place &c : centres)
			places.push_back(tileAt(world, c, width));
		for (int pass = 0; pass < 2; pass++) { // (once to warm what's kept, once timed)
			read.clear();
			const auto t0 = std::chrono::steady_clock::now();
			for (const std::vector<Place> &tile : places) {
				std::vector<Ground> g;
				g.reserve(tile.size());
				for (const Place &p : tile)
					g.push_back(world.ground(p, world.sunlight(p, std::nullopt)));
				read.push_back(std::move(g));
			}
			if (pass)
				std::printf("width %3d: every cell %.2f ms a tile (%.2f µs a cell)\n", width, 1e3 * secondsOf(t0) / tiles,
						1e6 * secondsOf(t0) / tiles / (SIDE * SIDE));
		}
		for (int stride : strides) {
			// the anchors' cost: what they'd read alone (warm, as above)
			const auto t0 = std::chrono::steady_clock::now();
			std::vector<int> lattice; // (every stride-th cell, and the last)
			for (int k = 0; k < SIDE; k += stride)
				lattice.push_back(k);
			if (lattice.back() != SIDE - 1)
				lattice.push_back(SIDE - 1);
			int anchors = 0;
			for (const std::vector<Place> &tile : places)
				for (int j : lattice)
					for (int i : lattice) {
						const Place &p = tile[(size_t)j * SIDE + i];
						world.ground(p, world.sunlight(p, std::nullopt));
						anchors++;
					}
			const double anchor_ms = 1e3 * secondsOf(t0) / tiles;
			// each cell from the four anchors round it: heights bilinear, wet and biome the nearest's
			std::vector<double> errors, top_errors;
			size_t wet_wrong = 0, biome_wrong = 0, cells = 0;
			const auto anchorBelow = [&](int k) { return std::min(k / stride * stride, SIDE - 1); };
			const auto anchorAbove = [&](int k) { return std::min(k / stride * stride + stride, SIDE - 1); };
			for (size_t t = 0; t < places.size(); t++) {
				const std::vector<Ground> &g = read[t];
				for (int j = 0; j < SIDE; j++)
					for (int i = 0; i < SIDE; i++) {
						const int i0 = anchorBelow(i), i1 = anchorAbove(i), j0 = anchorBelow(j), j1 = anchorAbove(j);
						const double fi = i1 > i0 ? (double)(i - i0) / (i1 - i0) : 0, fj = j1 > j0 ? (double)(j - j0) / (j1 - j0) : 0;
						const Cell a = cellOf(g[(size_t)j0 * SIDE + i0]), b = cellOf(g[(size_t)j0 * SIDE + i1]),
								   c = cellOf(g[(size_t)j1 * SIDE + i0]), d = cellOf(g[(size_t)j1 * SIDE + i1]);
						const auto lerp2 = [&](double va, double vb, double vc, double vd) {
							return (va * (1 - fi) + vb * fi) * (1 - fj) + (vc * (1 - fi) + vd * fi) * fj;
						};
						const Cell &nearest = fi < 0.5 ? (fj < 0.5 ? a : c) : (fj < 0.5 ? b : d);
						const Cell truth = cellOf(g[(size_t)j * SIDE + i]);
						errors.push_back(std::abs(lerp2(a.ground, b.ground, c.ground, d.ground) - truth.ground));
						top_errors.push_back(std::abs(lerp2(a.top, b.top, c.top, d.top) - truth.top));
						wet_wrong += nearest.wet != truth.wet;
						biome_wrong += nearest.biome != truth.biome;
						cells++;
					}
			}
			const auto pct = [&](std::vector<double> &v, double q) {
				std::sort(v.begin(), v.end());
				return v[std::min(v.size() - 1, (size_t)(q * (double)v.size()))];
			};
			double mean = 0;
			for (double e : errors)
				mean += e;
			mean /= (double)errors.size();
			std::printf("  stride %d: anchors %.2f ms a tile (%d each) | ground off by mean %.2f p95 %.2f max %.1f blocks (p95 %.2f cells)"
						" | top p95 %.2f | wet wrong %.1f%% biome wrong %.1f%%\n",
					stride, anchor_ms, anchors / tiles, mean, pct(errors, 0.95), errors.back(), pct(errors, 0.95) / width,
					pct(top_errors, 0.95), 100.0 * wet_wrong / cells, 100.0 * biome_wrong / cells);
		}
		// adaptive: anchors every 8 cells over the tile's 33² (its rim's last row left out), each quad read finer
		// while its corners disagree (their tops more than `limit` cells apart, or wet or biome differ), the rest
		// interpolated from its corners
		for (int limit_tenths : listOf("LIMITS", "5 10 20")) {
			const double limit = limit_tenths / 10.0 * width;
			size_t reads = 0, cells = 0, wet_wrong = 0;
			std::vector<double> errors;
			constexpr int N = 33;
			for (size_t t = 0; t < places.size(); t++) {
				const std::vector<Ground> &g = read[t];
				std::vector<char> got((size_t)N * N, 0);
				std::vector<double> top((size_t)N * N), ground((size_t)N * N);
				std::vector<char> wet((size_t)N * N);
				const auto at = [&](int i, int j) {
					const size_t k = (size_t)j * N + i;
					if (!got[k]) {
						got[k] = 1;
						reads++;
						const Cell c = cellOf(g[(size_t)j * SIDE + i]);
						top[k] = c.top;
						ground[k] = c.ground;
						wet[k] = c.wet;
					}
					return k;
				};
				std::vector<double> made((size_t)N * N, NAN);
				std::vector<char> made_wet((size_t)N * N, 0);
				std::function<void(int, int, int)> quad = [&](int i0, int j0, int s) {
					const size_t a = at(i0, j0), b = at(i0 + s, j0), c = at(i0, j0 + s), d = at(i0 + s, j0 + s);
					const double lo = std::min({ top[a], top[b], top[c], top[d] }), hi = std::max({ top[a], top[b], top[c], top[d] });
					const bool split = s > 1 && (hi - lo > limit || wet[a] != wet[b] || wet[a] != wet[c] || wet[a] != wet[d]);
					if (split) {
						const int h2 = s / 2;
						quad(i0, j0, h2);
						quad(i0 + h2, j0, h2);
						quad(i0, j0 + h2, h2);
						quad(i0 + h2, j0 + h2, h2);
						return;
					}
					for (int j = j0; j <= j0 + s; j++)
						for (int i = i0; i <= i0 + s; i++) {
							const size_t k = (size_t)j * N + i;
							if (got[k]) {
								made[k] = ground[k];
								made_wet[k] = wet[k];
								continue;
							}
							const double fi = (double)(i - i0) / s, fj = (double)(j - j0) / s;
							made[k] = (ground[a] * (1 - fi) + ground[b] * fi) * (1 - fj) + (ground[c] * (1 - fi) + ground[d] * fi) * fj;
							made_wet[k] = (fi < 0.5 ? (fj < 0.5 ? wet[a] : wet[c]) : (fj < 0.5 ? wet[b] : wet[d]));
						}
				};
				for (int j = 0; j + 8 < N + 1; j += 8)
					for (int i = 0; i + 8 < N + 1; i += 8)
						quad(i, j, 8);
				for (int j = 0; j < N; j++)
					for (int i = 0; i < N; i++) {
						const size_t k = (size_t)j * N + i;
						const Cell truth = cellOf(g[(size_t)j * SIDE + i]);
						errors.push_back(std::abs(made[k] - truth.ground));
						wet_wrong += made_wet[k] != truth.wet;
						cells++;
					}
			}
			std::sort(errors.begin(), errors.end());
			double mean = 0;
			for (double e : errors)
				mean += e;
			mean /= (double)errors.size();
			std::printf("  adaptive, limit %.1f cells: %.0f reads a tile (%.0f%%) | ground off by mean %.2f p95 %.2f p99 %.2f max %.1f blocks | wet wrong %.2f%%\n",
					limit_tenths / 10.0, (double)reads / tiles, 100.0 * reads / cells, mean, errors[(size_t)(0.95 * errors.size())],
					errors[(size_t)(0.99 * errors.size())], errors.back(), 100.0 * wet_wrong / cells);
		}
	}
	return 0;
}

namespace {

std::vector<int> listOf(const char *env, const char *otherwise)
{
	std::istringstream in(std::getenv(env) ? std::getenv(env) : otherwise);
	std::vector<int> out;
	for (int v; in >> v;)
		out.push_back(v);
	return out;
}

std::vector<Place> tileAt(const World &world, const Place &centre, int64_t width)
{
	const double round = 2 * M_PI * (double)world.radius() / ONE; // blocks round
	const fix cu = map::u(centre), cv = map::v(centre);
	std::vector<Place> out;
	out.reserve(SIDE * SIDE);
	for (int j = 0; j < SIDE; j++)
		for (int i = 0; i < SIDE; i++) {
			const double x = (double)(i - SIDE / 2) * width, y = (double)(j - SIDE / 2) * width;
			const fix u = cu + (fix)(x / round * ONE), v = cv + (fix)(y / (round / 2) * ONE);
			out.push_back(map::place(u & (ONE - 1), std::clamp<fix>(v, 0, ONE - 1)));
		}
	return out;
}

} // namespace
