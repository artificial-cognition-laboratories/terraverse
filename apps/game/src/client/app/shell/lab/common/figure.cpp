// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/common/figure.h"

namespace lab::figure {

void box(std::vector<shell::Quads::Quad> &out, v3f lo, v3f hi, video::SColor colour)
{
	const v3f c[8] = { { lo.X, lo.Y, lo.Z }, { hi.X, lo.Y, lo.Z }, { hi.X, hi.Y, lo.Z }, { lo.X, hi.Y, lo.Z },
		{ lo.X, lo.Y, hi.Z }, { hi.X, lo.Y, hi.Z }, { hi.X, hi.Y, hi.Z }, { lo.X, hi.Y, hi.Z } };
	struct Face { int k[4]; v3f normal; };
	const Face faces[6] = { { { 0, 1, 2, 3 }, v3f(0, 0, -1) }, { { 4, 7, 6, 5 }, v3f(0, 0, 1) }, { { 0, 3, 7, 4 }, v3f(-1, 0, 0) },
		{ { 1, 5, 6, 2 }, v3f(1, 0, 0) }, { { 3, 2, 6, 7 }, v3f(0, 1, 0) }, { { 0, 4, 5, 1 }, v3f(0, -1, 0) } };
	for (const Face &f : faces) {
		shell::Quads::Quad q;
		// (wound so (c1 − c0) × (c2 − c0) points out, the side shell::Quads draws: f.k lists them the other way round)
		for (int i = 0; i < 4; i++)
			q.corner[i] = c[f.k[3 - i]];
		q.normal = f.normal;
		for (video::SColor &each : q.colour)
			each = colour;
		out.push_back(q);
	}
}

void person(std::vector<shell::Quads::Quad> &out, v3f foot)
{
	box(out, foot + v3f(-HALF, 0, -0.12f), foot + v3f(HALF, 0.75f, 0.12f), video::SColor(255, 40, 50, 110));
	box(out, foot + v3f(-HALF, 0.75f, -0.13f), foot + v3f(HALF, 1.4f, 0.13f), video::SColor(255, 30, 140, 190));
	box(out, foot + v3f(-0.2f, 1.4f, -0.2f), foot + v3f(0.2f, TALL, 0.2f), video::SColor(255, 200, 160, 130));
}

} // namespace lab::figure
