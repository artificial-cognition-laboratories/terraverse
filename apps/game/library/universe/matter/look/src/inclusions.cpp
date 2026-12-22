// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/look/src/canvas.h"
#include <algorithm>
#include <cmath>
#include <numbers>

/*
	What's grown through the rock, as it's seen in a block: clumps of crystals on the tile's own pixels, each
	crystal a few pixels lit as a facet (its upper left bright, its lower right dark, a glint by its lustre) with
	a dark rim round the clump. How much of the face they cover comes from the grade (its share of the volume,
	drawn larger than it is so a lean ore still shows), how big a crystal is from its size, how many to a clump
	from how clumped it grows, and where they fall from the block's place, so no two blocks repeat. Veins and
	bands are sheets through the world (veins.cpp).
*/
namespace look::detail {

namespace {

constexpr float PI = std::numbers::pi_v<float>;

// Whether (dx, dy) from a crystal's centre is in it, of size r (pixels), by its habit
bool inside(Habit habit, float dx, float dy, float r, float turn);

} // namespace

void inclusions(Canvas &canvas, const Material &material, const Scale &scale, uint32_t seed, const Place &place)
{
	const int n = canvas.m;
	const std::vector<float> vol = volumes(material);
	Crystals crystals(canvas);
	const uint32_t where = noise::hash((uint32_t)place.x, (uint32_t)place.y, (uint32_t)place.z, (uint32_t)place.face);
	for (size_t k = 0; k < material.inclusions.size(); k++) {
		const Material::Inclusion &inc = material.inclusions[k];
		if (inc.habit == Habit::Vein || inc.habit == Habit::Band)
			continue;
		const uint32_t s0 = noise::hash(seed, (uint32_t)k, where, 11);
		// a crystal's radius in the tile's pixels; a speck is a pixel or two
		const float tile_px = scale.per_px / scale.style.samples;
		// (a few pixels across at most, as a block shows a crystal; a nodule may be bigger)
		const float most = inc.habit == Habit::Nodule ? n / 6.f : n / 10.f;
		float r = std::clamp(0.3f * scale.style.inclusion_px * tile_px * std::pow(inc.size, scale.style.inclusion_power), 0.5f, most);
		if (inc.habit == Habit::Speck)
			r = std::min(r, 0.6f * tile_px);
		// how much of the face it's seen to cover, and in how many clumps
		const float cover = std::min(0.4f, scale.style.coverage * std::pow(vol[k], 0.6f));
		const int per_clump = 1 + (int)std::lround(inc.cluster * 4);
		// too little to cover one clump of crystals that size: smaller crystals, never more than there is
		r = std::max(0.5f, std::min(r, std::sqrt(cover * n * n / (PI * per_clump))));
		const float area = PI * std::max(r, 0.7f) * std::max(r, 0.7f) * per_clump;
		const int clumps = std::clamp((int)std::lround(cover * n * n / area), 1, 64);
		for (int c = 0; c < clumps; c++) {
			const uint32_t h = noise::hash(s0, c);
			const float cx = noise::unit(h) * n, cy = noise::unit(h * 13u + 5) * n;
			for (int g = 0; g < per_clump; g++) {
				const uint32_t gh = noise::hash(h, g, 3);
				const float a = 2 * PI * noise::unit(gh), d = g == 0 ? 0 : r * (1.2f + noise::unit(gh * 7u) * 0.9f);
				const float x = cx + d * std::cos(a), y = cy + d * std::sin(a);
				const float rr = r * (0.7f + 0.6f * noise::unit(gh * 11u + 1));
				const float turn = PI * noise::unit(gh * 17u + 2);
				const int x0 = (int)std::floor(x - rr - 1), x1 = (int)std::ceil(x + rr + 1);
				const int y0 = (int)std::floor(y - rr - 1), y1 = (int)std::ceil(y + rr + 1);
				// the glint: the crystal's pixel nearest its upper left, inside it
				bool glinted = false;
				for (int py = y0; py <= y1; py++)
					for (int px = x0; px <= x1; px++) {
						const float dx = px + 0.5f - x, dy = py + 0.5f - y;
						if (!inside(inc.habit, dx, dy, rr, turn))
							continue;
						const float facing = std::clamp(-(dx + dy) / std::max(rr, 0.75f), -1.f, 1.f);
						const bool glint = !glinted && dx < 0 && dy < 0 && shine(inc.mineral.lustre).glint > 0.2f;
						glinted |= glint;
						crystals.put(px, py, inc.mineral, facing, glint, gh + px * 31u + py);
					}
			}
		}
	}
	crystals.rim(scale.style.outline);
}

void Crystals::put(int x, int y, const Mineral &mineral, float facing, bool glint, uint32_t seed)
{
	const int p = canvas.at(x, y);
	Rgb col = colours::vary(colours::rgb(mineral.colour), mineral.vary * 0.6f, seed);
	col = colours::scale(col, 1 + 0.28f * facing);
	if (mineral.clarity > 0) // a clear crystal: a little of the rock behind, and light coming back out
		col = colours::mix(col, colours::scale(canvas.colour[p], 0.7f), mineral.clarity * 0.2f);
	if (glint) {
		const float g = shine(mineral.lustre).glint;
		col = colours::mix(col, { 1, 1, 1 }, 0.55f * g);
	}
	canvas.colour[p] = col;
	canvas.alpha[p] = 1; // a crystal in glass is solid
	owner[p] = 1;
}

void Crystals::rim(float outline)
{
	const int n = canvas.m;
	std::vector<char> edge(n * n, 0);
	for (int y = 0; y < n; y++)
		for (int x = 0; x < n; x++) {
			if (owner[canvas.at(x, y)] >= 0)
				continue;
			const bool beside = owner[canvas.at(x + 1, y)] >= 0 || owner[canvas.at(x - 1, y)] >= 0
					|| owner[canvas.at(x, y + 1)] >= 0 || owner[canvas.at(x, y - 1)] >= 0;
			edge[canvas.at(x, y)] = beside;
		}
	for (int p = 0; p < n * n; p++)
		if (edge[p])
			canvas.colour[p] = colours::scale(canvas.colour[p], 1 - outline);
}

std::vector<float> volumes(const Material &material)
{
	float rest = 1, total = 0;
	for (const Material::Inclusion &inc : material.inclusions) {
		rest -= inc.share;
		total += inc.share / inc.mineral.density;
	}
	for (const Material::Part &part : material.matrix)
		total += std::max(0.f, rest) * part.share / part.mineral.density;
	std::vector<float> out;
	for (const Material::Inclusion &inc : material.inclusions)
		out.push_back(total > 0 ? inc.share / inc.mineral.density / total : 0.f);
	return out;
}

namespace {

bool inside(Habit habit, float dx, float dy, float r, float turn)
{
	r = std::max(r, 0.5f);
	const float c = std::cos(turn), s = std::sin(turn);
	const float u = (dx * c + dy * s) / r, v = (-dx * s + dy * c) / r;
	switch (habit) {
	case Habit::Cube: return std::max(std::fabs(dx), std::fabs(dy)) <= r * 0.9f;
	case Habit::Crystal: return std::fabs(u) * 0.75f + std::fabs(v) * 1.1f <= 1.05f;
	case Habit::Hexagon: return std::max(std::fabs(v) * 1.15f, std::fabs(u) + std::fabs(v) * 0.58f) <= 1.05f;
	case Habit::Flake: return std::hypot(u, v * 2.6f) <= 1.05f;
	default: return std::hypot(u, v) <= 1.05f; // grains, nodules, specks
	}
}

} // namespace

} // namespace look::detail
