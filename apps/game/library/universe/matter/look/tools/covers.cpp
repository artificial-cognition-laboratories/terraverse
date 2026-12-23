// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Every cover painted over a material, to look at by eye: look_covers <out.png> [material]. Each cover is a pair:
// its top over the material's, and a side (four blocks tall) with its fringe hanging from each block's top.
#include "library/universe/matter/look/look.h"
#include "library/platform/error/error.h"
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

int main(int argc, char **argv)
{
	if (argc < 2) {
		std::fprintf(stderr, "look_covers <out.png> [material]\n");
		return 2;
	}
	try {
		const look::Catalogue c = look::Catalogue::load(MATTER_DATA);
		const look::Catalogue::Entry *under = c.find(argc > 2 ? argv[2] : "loam");
		if (!under)
			under = &c.entries().front();
		const look::Tile ground = look::block(under->material, c.style(), 1);
		const int side = ground.size, zoom = 3, cell = side * zoom, gap = 8, n = (int)c.covers().size();
		const int w = 2 * (cell + gap) + gap, h = n * (cell + gap) + gap;
		std::vector<uint8_t> out((size_t)w * h * 4, 0);
		for (size_t i = 3; i < out.size(); i += 4)
			out[i] = 255;
		for (int k = 0; k < n; k++) {
			const look::Cover &cover = c.covers()[k];
			std::printf("%2d %s\n", k, cover.id.c_str());
			const look::CoverTiles t = look::cover(cover, c.style(), 1);
			for (int col = 0; col < 2; col++) {
				const look::Tile &over = col == 0 ? t.top : t.side;
				const int ox = gap + col * (cell + gap), oy = gap + k * (cell + gap);
				for (int y = 0; y < cell; y++)
					for (int x = 0; x < cell; x++) {
						const size_t s = ((size_t)(y / zoom) * side + x / zoom) * 4;
						const float a = over.rgba[s + 3] / 255.f;
						for (int ch = 0; ch < 3; ch++)
							out[((size_t)(oy + y) * w + ox + x) * 4 + ch] =
									(uint8_t)(ground.rgba[s + ch] * (1 - a) + over.rgba[s + ch] * a);
					}
			}
		}
		std::ofstream(argv[1], std::ios::binary) << look::png({ .size = w, .height = h, .rgba = out });
	} catch (const err::Error &e) {
		std::fprintf(stderr, "%s\n", e.render().c_str());
		return 1;
	}
	return 0;
}
