// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Every material in the tables painted to one PNG, to look at by eye: look_sheet <out.png> [size] [seed].
// Each is a 3×3 wall of blocks, each painted at its own place (veins run across them), in catalogue order (printed).
#include "library/universe/matter/look/look.h"
#include "library/platform/error/error.h"
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

int main(int argc, char **argv)
{
	if (argc < 2) {
		std::fprintf(stderr, "look_sheet <out.png> [size] [seed]\n");
		return 2;
	}
	try {
		const look::Catalogue c = look::Catalogue::load(MATTER_DATA);
		const look::Style style{ .size = argc > 2 ? std::stoi(argv[2]) : 16 };
		const uint32_t seed = argc > 3 ? (uint32_t)std::stoul(argv[3]) : 1;
		const int zoom = std::max(1, 64 / style.size), cell = style.size * 3 * zoom, gap = 6, cols = 7;
		const int n = (int)c.entries().size(), rows = (n + cols - 1) / cols;
		const int w = cols * (cell + gap) + gap, h = rows * (cell + gap) + gap;
		std::vector<uint8_t> out((size_t)w * h * 4, 0);
		for (size_t i = 3; i < out.size(); i += 4)
			out[i] = 255;
		for (int k = 0; k < n; k++) {
			const auto &e = c.entries()[k];
			std::printf("%2d %-16s %s\n", k, e.id.c_str(), e.name.c_str());
			std::vector<look::Tile> wall;
			for (int b = 0; b < 9; b++)
				wall.push_back(look::paint(e.material, style, seed + k, { .x = b % 3, .y = 2 - b / 3, .z = 0 }));
			const int ox = gap + (k % cols) * (cell + gap), oy = gap + (k / cols) * (cell + gap);
			for (int y = 0; y < cell; y++)
				for (int x = 0; x < cell; x++) {
					const int tx = (x / zoom) % style.size, ty = (y / zoom) % style.size;
					const look::Tile &t = wall[(y / zoom / style.size) * 3 + x / zoom / style.size];
					for (int ch = 0; ch < 4; ch++)
						out[((size_t)(oy + y) * w + ox + x) * 4 + ch] = t.rgba[((size_t)ty * style.size + tx) * 4 + ch];
				}
		}
		// a tile only by its bytes: the sheet's one is w wide, so it's written row by row as a square's would be
		std::ofstream(argv[1], std::ios::binary) << look::png({ .size = w, .height = h, .rgba = out });
	} catch (const err::Error &e) {
		std::fprintf(stderr, "%s\n", e.render().c_str());
		return 1;
	}
	return 0;
}

