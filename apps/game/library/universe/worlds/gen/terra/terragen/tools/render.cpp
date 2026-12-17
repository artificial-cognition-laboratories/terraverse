// Standalone terragen (no engine): renders a world code's grid as a PNG —
// shaded relief, lakes, rivers by flow — and prints how long the grid took and
// what share is land. For tuning generation by eye:
//   apps/game/library/universe/worlds/gen/terra/terragen/tools/tool.sh render apps/game/library/universe/worlds/gen/terra/terragen/tools/render.cpp
//   ./render TF28.dGVycmE out.png [scale] [relief|plates|provinces|settings|rain|season|biomes|fertility|currents|sediment|soil|uplift]
#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include "library/universe/worlds/gen/terra/terragen/src/out/worlds.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/sphere.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "library/universe/worlds/gen/terra/terragen/tools/png.h"
using namespace terragen;

int main(int argc, char **argv)
{
	if (argc < 3) {
		std::fprintf(stderr, "usage: render <code>[@body] <out.png> [scale] [mode]\n");
		return 2;
	}
	int scale = argc > 3 ? std::stoi(argv[3]) : 3;
	std::string mode = argc > 4 ? argv[4] : "relief";
	auto t0 = std::chrono::steady_clock::now();
	// <code>@<body>: another body of the world's system, as the game builds it
	const std::string arg = argv[1];
	const size_t at = arg.find('@');
	WorldCode code = WorldCode::decode(arg.substr(0, at));
	if (at != std::string::npos) {
		bool found = false;
		for (const BodyWorld &b : bodyWorlds(code, Atlas::standard(radiusOf(code) / 65536.0)))
			if (b.id == arg.substr(at + 1)) {
				code = b.code;
				found = true;
			}
		if (!found)
			throw std::invalid_argument("render: no body " + arg.substr(at + 1) + " to stand on");
	}
	std::shared_ptr<const Grid> g = gridFor(code);
	World world(code);
	double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

	const Sphere &sphere = gridSphere();
	double land = 0, all = 0;
	int lakes = 0, rivers = 0;
	for (int i = 0; i < g->size(); i++) {
		all += sphere.area(i);
		land += g->base[i] >= 0 ? sphere.area(i) : 0;
		lakes += g->lake[i];
		rivers += g->river(i);
	}
	// hypsometry: how much of the land stands under 500 m and over 2 km (a unit is 5 km)
	double low = 0, high = 0;
	for (int i = 0; i < g->size(); i++)
		if (g->eroded[i] >= 0) {
			low += g->eroded[i] < ONE / 10 ? sphere.area(i) : 0;
			high += g->eroded[i] > ONE * 2 / 5 ? sphere.area(i) : 0;
		}
	std::printf("land under 500 m %.0f%%, over 2 km %.0f%%\n", 100.0 * low / std::max(1.0, land), 100.0 * high / std::max(1.0, land));
	std::printf("grid %.0f ms · land %.1f%% (asked %.0f%%) · lakes %d cells · rivers %d cells\n",
		ms, 100.0 * land / all, 100.0 * code.land / ONE, lakes, rivers);

	// each setting's share of the land (sprint 120: none over 35%, six or more
	// on an Earth), its median height, and its relief: the median and 90th
	// percentile of the fall to its lowest neighbour (m, a unit is 5 km)
	{
		double share[(int)Setting::Count] = {};
		std::vector<double> height[(int)Setting::Count], relief[(int)Setting::Count];
		for (int i = 0; i < g->size(); i++)
			if (g->eroded[i] >= 0) {
				const int s = (int)g->setting[i];
				share[s] += sphere.area(i);
				fix low = g->eroded[i];
				for (const int32_t *p = sphere.neighboursBegin(i); p != sphere.neighboursEnd(i); p++)
					low = std::min(low, std::max<fix>(0, g->eroded[*p]));
				height[s].push_back(g->eroded[i] * 5000.0 / ONE);
				relief[s].push_back((g->eroded[i] - low) * 5000.0 / ONE);
			}
		const auto at = [](std::vector<double> v, double q) {
			if (v.empty()) return 0.0;
			std::nth_element(v.begin(), v.begin() + (ptrdiff_t)(q * (v.size() - 1)), v.end());
			return v[(size_t)(q * (v.size() - 1))];
		};
		for (int s = 0; s < (int)Setting::Count; s++)
			if (share[s] > 0)
				std::printf("  %-13s %5.1f%%  height %5.0f m  relief %4.0f / %4.0f m\n", SETTINGS[s].name, 100.0 * share[s] / std::max(1.0, land),
						at(height[s], 0.5), at(relief[s], 0.5), at(relief[s], 0.9));
	}

	// the map, equirectangular: each pixel the cell at its place
	const int MAP = 256;
	int W = MAP * scale;
	std::vector<unsigned char> rgb((size_t)W * W * 3);
	for (int y = 0; y < W; y++)
		for (int x = 0; x < W; x++) {
			int cx = x / scale, cz = y / scale;
			const fix pu = ratio(2 * cx + 1, 2 * MAP), pv = ratio(2 * cz + 1, 2 * MAP);
			const Place at = map::place(pu, pv);
			int i = world.cell(at);
			double e = g->eroded[i] / 65536.0;
			int ie = world.cell(map::place(pu < ratio(1, MAP) ? pu + ONE - ratio(1, MAP) : pu - ratio(1, MAP), std::max<fix>(pv - ratio(1, MAP), ratio(1, 2 * MAP))));
			double shade = 1 + (g->eroded[ie] - g->eroded[i]) / 65536.0 * 18;
			double r, gg, b;
			if (e < 0) { double d = std::max(0.0, 1 + e * 1.4); r = 20 * d; gg = 50 + 50 * d; b = 110 + 70 * d; }
			else if (e < 0.15) { r = 90 + 200 * e; gg = 150 + 100 * e; b = 70; }
			else if (e < 0.45) { r = 120 + 100 * (e - 0.15); gg = 160 - 120 * (e - 0.15); b = 80; }
			else { double s = std::min(1.0, (e - 0.45) * 2); r = 140 + 100 * s; gg = 125 + 115 * s; b = 115 + 125 * s; }
			if (e >= 0) { r *= shade; gg *= shade; b *= shade; }
			if (!code.processes.water) { // a dry body: grey by height, all of it shaded; the maria dark
				r = gg = b = std::clamp(150 + 160 * e, 40.0, 230.0) * shade * (g->mare[i] > 0 ? 0.5 : 1.0);
			}
			if (mode == "plates") {
				// each plate its own tint; boundaries red (converging), cyan (spreading), yellow (sliding)
				const Tectonics &t = g->tectonics;
				unsigned k = t.plate[i] * 2654435761u;
				double tint = e < 0 ? 0.45 : 0.85;
				r = (60 + (k >> 8) % 160) * tint; gg = (60 + (k >> 16) % 160) * tint; b = (60 + (k >> 24) % 160) * tint;
				if (t.distance[i] == 0) {
					if (t.boundary[i] == Boundary::Convergent) { r = 240; gg = 40; b = 40; }
					else if (t.boundary[i] == Boundary::Divergent) { r = 40; gg = 220; b = 240; }
					else { r = 240; gg = 220; b = 40; }
				}
			} else if (mode == "settings") {
				// each setting its own colour (setting.h's order); the sea dark
				static const unsigned char SC[(int)Setting::Count][3] = {
					{ 150, 140, 120 }, { 200, 190, 140 }, { 120, 170, 90 }, { 220, 150, 80 }, { 70, 50, 60 }, { 60, 200, 200 },
					{ 100, 130, 200 }, { 230, 220, 170 }, { 200, 60, 50 }, { 150, 90, 120 }, { 170, 200, 110 }, { 240, 240, 240 },
					{ 230, 120, 40 }, { 50, 30, 30 }, { 60, 140, 160 }, { 30, 50, 90 }, { 160, 160, 160 }, { 80, 80, 80 } };
				const unsigned char *sc = SC[(int)g->setting[i]];
				r = sc[0] * shade; gg = sc[1] * shade; b = sc[2] * shade;
			} else if (mode == "provinces") {
				static const unsigned char PC[7][3] = { { 150, 140, 130 }, { 170, 80, 70 }, { 210, 140, 60 },
					{ 90, 170, 160 }, { 120, 170, 90 }, { 60, 40, 40 }, { 40, 70, 130 } };
				const unsigned char *pc = PC[(int)g->province[i]];
				r = pc[0] * shade; gg = pc[1] * shade; b = pc[2] * shade;
			} else if (mode == "rain") {
				// the year's rain: brown (dry) through green to deep blue (soaked), log scale
				double t = std::clamp((std::log2(g->rain(i) / 65536.0) + 2.5) / 4.5, 0.0, 1.0);
				r = 200 - 180 * t; gg = 160 + 40 * std::sin(t * 3.14) - 60 * t; b = 70 + 170 * t;
				r *= shade; gg *= shade; b *= shade;
			} else if (mode == "season") {
				// when it rains: red summer, blue winter, grey even; darker where dry
				Column c = world.column(at, world.sunlight(at, std::nullopt));
				double s = c.season / 65536.0, amount = std::clamp(0.4 + c.wet / 65536.0 * 0.6, 0.2, 1.0);
				r = (140 + 110 * std::max(0.0, s) - 100 * std::max(0.0, -s)) * amount;
				gg = (140 - 70 * std::fabs(s)) * amount;
				b = (140 + 110 * std::max(0.0, -s) - 100 * std::max(0.0, s)) * amount;
			} else if (mode == "biomes") {
				static const unsigned char BC[(int)Biome::Count][3] = { { 18, 52, 96 }, { 30, 84, 140 }, { 200, 220, 235 },
					{ 214, 200, 140 }, { 222, 190, 118 }, { 176, 170, 84 }, { 104, 160, 72 }, { 52, 116, 56 }, { 28, 120, 60 },
					{ 60, 100, 80 }, { 150, 160, 140 }, { 120, 116, 110 }, { 236, 240, 244 }, { 96, 140, 40 }, { 160, 150, 96 },
					{ 168, 166, 160 }, { 84, 84, 88 }, { 164, 83, 44 }, { 216, 194, 60 }, { 232, 226, 214 }, { 74, 110, 84 }, { 132, 170, 70 } };
				const unsigned char *bc = BC[(int)world.column(at, world.sunlight(at, std::nullopt)).biome];
				r = bc[0] * shade; gg = bc[1] * shade; b = bc[2] * shade;
			} else if (mode == "currents") {
				// what the currents do to the heat: red warmer than the latitude, blue colder
				double a = std::clamp(g->sea_heat[i] / 65536.0 / 0.25, -1.0, 1.0);
				double base = e < 0 ? 70 : 150;
				r = base + 170 * std::max(0.0, a) - 40 * std::max(0.0, -a);
				gg = base - 40 * std::fabs(a);
				b = base + 170 * std::max(0.0, -a) - 40 * std::max(0.0, a);
				if (e >= 0) { r *= shade; gg *= shade; b *= shade; }
			} else if (mode == "sediment") {
				// what rivers laid down: grey nothing, through yellow to deep orange (ten blocks or more)
				double a = alluvium(g->sediment[i]) / 65536.0;
				if (e >= 0) { r = (110 + 130 * a) * shade; gg = (110 + 40 * a) * shade; b = (110 - 90 * a) * shade; }
				else { r = 20 + 120 * a; gg = 50 + 60 * a; b = 130 - 60 * a; }
				// placers (gold, tin) in red, by how rich
				const double pl = g->placer[i] / 65536.0;
				if (pl > 0) { r = 160 + 95 * pl; gg = 40; b = 40; }
			} else if (mode == "uplift") {
				// how fast the land's pushed up now (the history's belt): black none, red the most
				const double u = g->tectonics.belt[i] / 65536.0;
				r = e < 0 ? 30 : 40 + 215 * u; gg = e < 0 ? 40 : 40 + 60 * (1 - u); b = e < 0 ? 80 : 40;
			} else if (mode == "age") {
				// how long the crust has stood still: shields deep violet, young belts and rifts orange
				const double st = g->tectonics.stable[i] / 65536.0;
				if (e >= 0) { r = (230 - 150 * st) * shade; gg = (140 - 80 * st) * shade; b = (60 + 120 * st) * shade; }
			} else if (mode == "fertility") {
				double f = g->fertility[i] / 65536.0;
				if (e >= 0) { r = (90 + 80 * (1 - f)) * shade; gg = (70 + 120 * f) * shade; b = 50 * shade; }
			} else if (mode == "soil" && e >= 0) {
				// what the ground is made of, as the globe shows it (planetarium/paint.cpp):
				// each cell's regional soil
				const World::RegionalSoil &rs = world.regionalSoil();
				const double sa = world.between(rs.sand, at) / 65536.0, si = world.between(rs.silt, at) / 65536.0,
						cl = world.between(rs.clay, at) / 65536.0, st = world.between(rs.stones, at) / 65536.0,
						dark = std::min(1.0, world.between(rs.organic, at) / 65536.0 * 1.8);
				const double SAND[3] = { 222, 200, 150 }, SILT[3] = { 150, 132, 108 }, CLAY[3] = { 168, 108, 82 }, PEAT[3] = { 52, 40, 30 },
						STONE[3] = { 128, 124, 120 };
				double c[3];
				for (int k = 0; k < 3; k++)
					c[k] = ((SAND[k] * sa + SILT[k] * si + CLAY[k] * cl) * (1 - dark) + PEAT[k] * dark) * (1 - st * 0.8) + STONE[k] * st * 0.8;
				r = c[0]; gg = c[1]; b = c[2];
			}
			if (mode != "relief") {
			} else if (g->lake[i]) { r = 60; gg = 150; b = 210; }
			else if (g->river(i)) {
				double s = std::min(1.0, std::sqrt((double)g->drained[i] / g->river_threshold) / 6);
				r = 40 - 20 * s; gg = 110 + 40 * s; b = 220;
			}
			size_t o = ((size_t)y * W + x) * 3;
			rgb[o] = (unsigned char)std::clamp(r, 0.0, 255.0);
			rgb[o + 1] = (unsigned char)std::clamp(gg, 0.0, 255.0);
			rgb[o + 2] = (unsigned char)std::clamp(b, 0.0, 255.0);
		}
	// volcanoes: white (active) and grey rings
	if (mode == "plates" || mode == "provinces") {
		for (const Volcano &v : g->volcanoes) {
			int cx = (int)(((int64_t)map::u(v.at) * MAP) >> FRAC), cz = (int)(((int64_t)map::v(v.at) * MAP) >> FRAC);
			for (int dy = -2; dy <= 2; dy++)
				for (int dx = -2; dx <= 2; dx++) {
					int px = cx * scale + dx, py = cz * scale + dy;
					if (px < 0 || py < 0 || px >= W || py >= W) continue;
					size_t o = ((size_t)py * W + px) * 3;
					unsigned char c = v.active ? 255 : 150;
					rgb[o] = c; rgb[o + 1] = c; rgb[o + 2] = c;
				}
		}
		std::printf("volcanoes %zu (%d active)\n", g->volcanoes.size(),
			(int)std::count_if(g->volcanoes.begin(), g->volcanoes.end(), [](const Volcano &v) { return v.active; }));
	}
	png(argv[2], W, W, rgb);
}
