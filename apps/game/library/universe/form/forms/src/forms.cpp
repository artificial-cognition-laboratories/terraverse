// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/form/forms/src/forms.h"

#include <array>

namespace forms {

namespace {
constexpr int STEPS = 4;
// a box of quarters, low corner inclusive to high exclusive, each 0–4 (defined here: the table below is built of them)
constexpr Quarters box(int x0, int y0, int z0, int x1, int y1, int z1)
{
	Quarters q = 0;
	for (int y = y0; y < y1; y++)
		for (int z = z0; z < z1; z++)
			for (int x = x0; x < x1; x++)
				q |= Quarters(1) << (x + STEPS * z + STEPS * STEPS * y);
	return q;
}

Quarters turned(Quarters q, int times);
Quarters flipped(Quarters q);
constexpr bool has(Quarters q, int x, int y, int z) { return q >> (x + STEPS * z + STEPS * STEPS * y) & 1; }

struct Row {
	std::string_view name, title;
	Quarters made; // facing north, right way up
	bool held;     // a player takes it in hand, as a block of its own in the catalogue; the rest are only laid by scenes
};

// each made facing north, as forms.ts makes it
constexpr std::array<Row, KINDS> TABLE = { {
	{ "slab", "Slab", box(0, 0, 0, 4, 2, 4), true },                              // the lower half
	{ "plate", "Plate", box(0, 0, 0, 4, 1, 4), false },                            // a quarter thick on the floor
	{ "half", "Half", box(0, 0, 2, 4, 4, 4), false },                              // the north half, floor to top
	{ "panel", "Panel", box(0, 0, 3, 4, 4, 4), false },                            // a quarter thick against its north face
	{ "stairs", "Stairs", box(0, 0, 0, 4, 2, 4) | box(0, 2, 2, 4, 4, 4), true },  // the lower half and the north half's top
	{ "pane", "Pane", box(0, 0, 1, 4, 4, 2), false },                              // a quarter thick, running east-west
	{ "post", "Post", box(1, 0, 1, 3, 4, 3), false },                              // half a block square, standing
	{ "beam", "Beam", box(0, 2, 1, 4, 4, 3), false },                              // half a block square, east-west at the top
} };
} // namespace

bool held(Kind kind)
{
	return TABLE[size_t(kind)].held;
}

std::optional<Kind> named(std::string_view name)
{
	for (size_t i = 0; i < TABLE.size(); i++)
		if (TABLE[i].name == name)
			return Kind(i);
	return std::nullopt;
}

std::string_view name(Kind kind) { return TABLE[size_t(kind)].name; }
std::string_view title(Kind kind) { return TABLE[size_t(kind)].title; }

Quarters quarters(Kind kind, Facing facing, bool upside)
{
	Quarters q = TABLE[size_t(kind)].made;
	if (upside)
		q = flipped(q);
	return turned(q, int(facing));
}

shape::Shape widen(Quarters q)
{
	shape::Shape s;
	for (int y = 0; y < shape::STEPS; y++)
		for (int z = 0; z < shape::STEPS; z++) {
			uint16_t row = 0;
			for (int x = 0; x < STEPS; x++)
				if (has(q, x, y / 4, z / 4))
					row |= uint16_t(0xF << (4 * x));
			s.setRow(y, z, row);
		}
	return s;
}

namespace {

// a quarter turn clockwise seen from above (north to east), `times` times: what's at (x, y, z) was at (3 − z, y, x)
Quarters turned(Quarters q, int times)
{
	for (int t = ((times % 4) + 4) % 4; t > 0; t--) {
		Quarters out = 0;
		for (int y = 0; y < STEPS; y++)
			for (int z = 0; z < STEPS; z++)
				for (int x = 0; x < STEPS; x++)
					if (has(q, STEPS - 1 - z, y, x))
						out |= Quarters(1) << (x + STEPS * z + STEPS * STEPS * y);
		q = out;
	}
	return q;
}

Quarters flipped(Quarters q)
{
	Quarters out = 0;
	for (int y = 0; y < STEPS; y++)
		out |= (q >> (16 * (STEPS - 1 - y)) & 0xFFFF) << (16 * y);
	return out;
}

} // namespace

} // namespace forms
