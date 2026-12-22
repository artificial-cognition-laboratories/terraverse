// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Every herb's stages side by side on a strip of ground, its pictures after them, a row a herb, to one PNG: to see
// the painter by eye. herbgen_sheet <herbs.json> <out.png> [scale] [id…]; the rows' order is printed.
#include "library/universe/worlds/gen/flora/herbgen/herbgen.h"
#include "library/universe/worlds/gen/flora/herbgen/tools/io.h"
#include <algorithm>
#include <iostream>

using namespace herbgen;

int main(int argc, char **argv)
{
	if (argc < 3) {
		std::cerr << "herbgen_sheet <herbs.json> <out.png> [scale] [id…]\n";
		return 2;
	}
	try {
		const int scale = argc > 3 ? std::max(1, std::atoi(argv[3])) : 2;
		std::vector<std::string> only(argv + std::min(argc, 4), argv + argc);
		std::vector<Herb> herbs;
		for (const Herb &h : read(io::readJson(argv[1])))
			if (only.empty() || std::find(only.begin(), only.end(), h.id) != only.end())
				herbs.push_back(h);
		const int gap = 4;
		struct Row { std::vector<Image> images; int height = 0, width = 0; };
		std::vector<Row> rows;
		// rows laid in columns, a column at most TALL pixels, so the sheet's near square
		const int TALL = 700;
		struct Place { int x, y; };
		std::vector<Place> at;
		int width = 0, height = 0, colX = 0, colW = 0, y = 0;
		for (const Herb &h : herbs) {
			Row r;
			for (const Stage &s : stages(h))
				r.images.push_back(paint(h, s));
			r.images.push_back(icon(h, Icon::Produce));
			r.images.push_back(icon(h, Icon::Seed));
			for (const Image &i : r.images) {
				r.width += i.width + gap;
				r.height = std::max(r.height, i.height);
			}
			r.height += gap + 3;
			if (y > 0 && y + r.height > TALL) {
				colX += colW + 8;
				colW = 0;
				y = 0;
			}
			at.push_back({ colX, y });
			y += r.height;
			colW = std::max(colW, r.width);
			width = std::max(width, colX + colW);
			height = std::max(height, y);
			rows.push_back(std::move(r));
			std::cout << h.id << "\n";
		}
		Image sheet{ width * scale, height * scale, std::vector<uint8_t>((size_t)width * height * scale * scale * 4, 0) };
		const auto put = [&](int x, int y, uint32_t c) {
			for (int dy = 0; dy < scale; dy++)
				for (int dx = 0; dx < scale; dx++) {
					uint8_t *o = &sheet.rgba[((size_t)(y * scale + dy) * sheet.width + x * scale + dx) * 4];
					o[0] = c >> 16 & 255, o[1] = c >> 8 & 255, o[2] = c & 255, o[3] = 255;
				}
		};
		for (size_t n = 0; n < rows.size(); n++) {
			const Row &r = rows[n];
			for (int yy = 0; yy < r.height; yy++)
				for (int x = 0; x < r.width; x++)
					put(at[n].x + x, at[n].y + yy, yy >= r.height - 3 ? 0x5a4030 : 0x26323e);
			int left = at[n].x;
			for (const Image &i : r.images) {
				const int base = at[n].y + r.height - 3 - i.height;
				for (int yy = 0; yy < i.height; yy++)
					for (int x = 0; x < i.width; x++) {
						const uint8_t *p = &i.rgba[((size_t)yy * i.width + x) * 4];
						if (p[3])
							put(left + x, base + yy, (uint32_t)p[0] << 16 | p[1] << 8 | p[2]);
					}
				left += i.width + gap;
			}
		}
		io::writeFile(argv[2], png(sheet));
	} catch (const std::exception &e) {
		std::cerr << "herbgen_sheet: " << e.what() << "\n";
		return 1;
	}
}
