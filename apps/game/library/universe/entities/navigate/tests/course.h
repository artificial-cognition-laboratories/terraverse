// Terraverse: a course, drawn: layers of nodes from the lowest up, each a picture seen from above (x across, z down).
//
//   #  a whole block      _  a slab (half)     /  a stair (half at its middle)   |  a fence (a block and a half)
//   ~  water              !  lava              H  a ladder                       D  a shut door, across the way in z
//   E  the edge of the ground, past which is another grid
//   ?  never seen         S  where it starts   G  where it's going               .  or space: open
//
// Under the lowest layer it's all rock; past the picture's edge, a wall on every layer (nothing goes round).
#pragma once

#include "library/universe/entities/navigate/navigate.h"
#include "library/vendors/doctest/doctest.h"
#include <string>
#include <vector>

namespace course {

using namespace navigate;
using Layers = std::vector<std::vector<std::string>>;

struct Course
{
	Memory memory;
	v3s16 start, goal;
	Window window() const { return memory.window(start); }
	v3f foot(v3s16 p) const { return v3f(p.X, p.Y - 0.5f, p.Z); }
	plan::Ask ask() const
	{
		return { .from = foot(start), .goal = { .at = foot(goal), .within = 0.4f, .height = 0.6f } };
	}
	plan::Route route() const { return plan::route(window(), ask()); }
};

inline Cell cell(char c)
{
	Cell out{ .what = (u16)c, .is = Cell::KNOWN };
	const auto stands = [&](u8 top) { out.top = top; out.sides.fill(top); };
	switch (c) {
	case '#': stands(16); out.is |= Cell::OPAQUE; break;
	case '_': stands(8); break;
	case '/': stands(8); out.sides[1] = 16; break; // up toward +x
	case '|': stands(24); break;
	case '~': out.is |= Cell::WATER; break;
	case '!': out.is |= Cell::HARM; break;
	case 'H': out.is |= Cell::CLIMB; break;
	case 'D': out.is |= Cell::DOOR; out.sides[2] = 16; break; // its leaf along −z
	case 'E': out.is |= Cell::EDGE; break;
	case '?': return Cell{};
	default: out.what = '.';
	}
	return out;
}

inline Course make(const Layers &layers)
{
	Course out;
	const int deep = (int)layers[0].size(), wide = (int)layers[0][0].size();
	const Cell rock = cell('#');
	for (int y = -8; y < (int)layers.size() + 4; y++)
		for (int z = -1; z <= deep; z++)
			for (int x = -1; x <= wide; x++) {
				const v3s16 p(x, y, z);
				if (y < 0 || x < 0 || z < 0 || x == wide || z == deep) {
					out.memory.set(p, rock);
					continue;
				}
				const char c = y < (int)layers.size() ? layers[y][z][x] : '.';
				if (c == 'S')
					out.start = p;
				if (c == 'G')
					out.goal = p;
				out.memory.set(p, cell(c));
			}
	return out;
}

inline int count(const plan::Route &r, How how)
{
	int n = 0;
	for (const plan::Step &s : r.steps)
		n += s.how == how;
	return n;
}

} // namespace course
