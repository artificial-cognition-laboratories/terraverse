// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/base/lattice.h"
#include <algorithm>
#include <cstdlib>

namespace terragen::lattice {

OnFace onFace(const Place &p, int64_t nodes)
{
	const int64_t c[3] = { p.x, p.y, p.z };
	int k = 0;
	for (int m = 1; m < 3; m++)
		if (std::abs(c[m]) > std::abs(c[k]))
			k = m;
	const int64_t big = std::abs(c[k]);
	const int64_t u = c[(k + 1) % 3], v = c[(k + 2) % 3];
	// (u + big) / (2 big) of the face, in nodes, fixed
	const auto across = [&](int64_t w) { return std::clamp<int64_t>(((w + big) * nodes << FRAC) / (2 * big), 0, nodes << FRAC); };
	return { k * 2 + (c[k] < 0), across(u), across(v) };
}

Place nodeAt(int face, int64_t i, int64_t j, int64_t nodes)
{
	const int k = face / 2;
	int64_t c[3];
	c[k] = face % 2 ? -nodes : nodes;
	c[(k + 1) % 3] = 2 * i - nodes;
	c[(k + 2) % 3] = 2 * j - nodes;
	return placeOf(c[0], c[1], c[2]);
}

Cell cellOf(const Place &p, int64_t nodes)
{
	const OnFace on = onFace(p, nodes);
	const int64_t i = std::min(on.a >> FRAC, nodes - 1), j = std::min(on.b >> FRAC, nodes - 1);
	return { on.face, i, j, (fix)(on.a - (i << FRAC)), (fix)(on.b - (j << FRAC)) };
}

} // namespace terragen::lattice
