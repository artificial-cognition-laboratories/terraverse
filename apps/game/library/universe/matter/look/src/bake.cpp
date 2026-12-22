// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/look/look.h"
#include "library/universe/matter/look/errors.gen.h"
#include "library/platform/error/error.h"
#include <algorithm>
#include <fstream>

namespace look {

Tile block(const Material &material, const Style &style, uint32_t seed)
{
	const int n = style.size, side = n * SPAN;
	Tile out{ .size = side, .rgba = std::vector<uint8_t>((size_t)side * side * 4) };
	// the world's grid seen from the south: block (x, y) at column x, row SPAN − 1 − y (rows run down)
	for (int by = 0; by < SPAN; by++)
		for (int bx = 0; bx < SPAN; bx++) {
			const Tile t = paint(material, style, seed, { .x = bx, .y = by, .z = 0, .face = Face::South });
			const int ox = bx * n, oy = (SPAN - 1 - by) * n;
			for (int y = 0; y < n; y++)
				std::copy_n(t.rgba.begin() + (long)y * n * 4, n * 4, out.rgba.begin() + ((long)(oy + y) * side + ox) * 4);
		}
	return out;
}

std::string texture(const std::string &id)
{
	return "tf_material_" + id + ".png";
}

void bake(const Catalogue &catalogue, const std::string &dir)
{
	// one seed for all: a texture changes only when its material or the painter does
	constexpr uint32_t SEED = 1;
	for (const Catalogue::Entry &e : catalogue.entries()) {
		const std::string path = dir + "/" + texture(e.id);
		std::ofstream f(path, std::ios::binary);
		f << png(block(e.material, catalogue.style(), SEED));
		if (!f)
			err::fail(errors::CantWrite, { .detail = path });
	}
}

} // namespace look
