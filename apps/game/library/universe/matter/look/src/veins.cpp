// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/look/src/canvas.h"
#include <algorithm>
#include <cmath>

/*
	Veins and bands: sheets through the world, not marks on a tile. Each is a plane, warped and repeating every
	few metres along its normal (as far apart as its width over its grade), and every face a block shows cuts it
	where that face really is, so a vein runs on from block to block. Along it the sheet swells and pinches, and
	across it the mineral thins out from its core: solid, then broken at its edges, then a halo of loose crystals
	in the rock. A band lies near level, thick and close; a vein at any angle, thin and far apart.

	TEMP(22 Dec, sprint 192): the sheets are the painter's own. Where a vein runs is geology: terragen will own
	it (fixed point), the generator place its blocks by it, and this only draw what it says.
*/
namespace look::detail {

namespace {

struct V3
{
	float x, y, z;
};

// The world point of a face's pixel (i, j) of n: metres, rows from the top
V3 pointOf(const Place &place, int i, int j, int n);

// One sheet, as an inclusion and a seed make it
struct Sheet
{
	V3 normal;
	float width;   // m, at its usual thickness
	float spacing; // m between one and the next
	uint32_t seed;
	// Where p is across the nearest sheet: 0 at its middle, 1 at its edge
	float across(const V3 &p) const;
};
Sheet sheetOf(const Material::Inclusion &inc, float volume, const Style &style, uint32_t seed);

} // namespace

void veins(Canvas &canvas, const Material &material, const Scale &scale, uint32_t seed, const Place &place)
{
	const int n = canvas.m;
	const std::vector<float> vol = volumes(material);
	Crystals crystals(canvas);
	for (size_t k = 0; k < material.inclusions.size(); k++) {
		const Material::Inclusion &inc = material.inclusions[k];
		if (inc.habit != Habit::Vein && inc.habit != Habit::Band)
			continue;
		const Sheet sheet = sheetOf(inc, vol[k], scale.style, noise::hash(seed, (uint32_t)k, 21));
		for (int j = 0; j < n; j++)
			for (int i = 0; i < n; i++) {
				const V3 p = pointOf(place, i, j, n);
				const float a = sheet.across(p);
				// each world pixel's own chance, the same on every face that shows it
				const float u = noise::unit(noise::hash((uint32_t)std::lround(p.x * n * 2), (uint32_t)std::lround(p.y * n * 2),
						(uint32_t)std::lround(p.z * n * 2), sheet.seed));
				bool in = a < 0.65f;                                  // its core
				in = in || (a < 1 && u < (1 - a) / 0.35f);            // its broken edge
				in = in || (a < 3 && u < 0.14f * (3 - a) / 2);        // loose crystals about it
				if (!in)
					continue;
				const float facing = std::clamp(0.6f - a * 0.8f + (u - 0.5f) * 0.6f, -1.f, 1.f);
				crystals.put(i, j, inc.mineral, facing, a < 0.3f && u < 0.06f, sheet.seed + i * 131u + j);
			}
	}
	crystals.rim(scale.style.outline * 0.7f);
}

namespace {

V3 pointOf(const Place &place, int i, int j, int n)
{
	const float u = (i + 0.5f) / n, v = (j + 0.5f) / n;
	const float x = (float)place.x, y = (float)place.y, z = (float)place.z;
	switch (place.face) {
	case Face::Top: return { x + u, y + 1, z + v };
	case Face::Bottom: return { x + u, y, z + 1 - v };
	case Face::South: return { x + u, y + 1 - v, z };
	case Face::North: return { x + 1 - u, y + 1 - v, z + 1 };
	case Face::East: return { x + 1, y + 1 - v, z + u };
	case Face::West: return { x, y + 1 - v, z + 1 - u };
	}
	return { x, y, z };
}

Sheet sheetOf(const Material::Inclusion &inc, float volume, const Style &style, uint32_t seed)
{
	// a band lies near level; a vein at any angle, never quite flat
	const float a = 6.2832f * noise::unit(noise::hash(seed, 1));
	const float tilt = inc.habit == Habit::Band ? 0.15f * noise::unit(noise::hash(seed, 2))
	                                            : 0.35f + 1.1f * noise::unit(noise::hash(seed, 2));
	const V3 normal{ std::sin(tilt) * std::cos(a), std::cos(tilt), std::sin(tilt) * std::sin(a) };
	const float width = std::clamp(inc.size / 1000.f * style.vein_scale, 1.5f / 16, 3.f);
	const float spacing = std::clamp(width / std::max(volume, 1e-4f), 2 * width + 0.5f, 24.f);
	return { normal, width, spacing, seed };
}

float Sheet::across(const V3 &p) const
{
	// warped: the sheet bends over metres, and wiggles a little over a hand's width
	const float bend = 0.7f * (noise::space(p.x / 3, p.y / 3, p.z / 3, seed) * 2 - 1)
			+ 0.06f * (noise::space(p.x * 2.5f, p.y * 2.5f, p.z * 2.5f, seed + 1) * 2 - 1);
	const float t = p.x * normal.x + p.y * normal.y + p.z * normal.z + bend;
	const float off = t - spacing * std::round(t / spacing);
	// and it swells and pinches along its length
	const float swell = 0.3f + 1.4f * noise::space(p.x / 2.5f + 17, p.y / 2.5f, p.z / 2.5f, seed + 2);
	return std::fabs(off) / std::max(width * swell / 2, 1e-3f);
}

} // namespace

} // namespace look::detail
