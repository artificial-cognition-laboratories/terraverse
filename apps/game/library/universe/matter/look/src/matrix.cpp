// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/look/src/canvas.h"
#include <algorithm>
#include <cmath>
#include <numbers>

/*
	The rock itself: grains as cells of a wrapped Voronoi, each one mineral chosen by its share of the
	volume, lying as the fabric says. Banded rocks sort dark minerals from light along wavy bands;
	foliated ones stretch their grains flat; clastic ones are grains in a finer cement; glass has no
	grains, only a smooth wander and its curved fractures.
*/
namespace look::detail {

namespace {



// The nearest grain to a point and how close it is to the next: its cell and the edge distance
struct Near
{
	int i, j;
	float f1, f2;
};
Near nearest(float x, float y, int cx, int cy, int m, uint32_t seed);

void glass(Canvas &canvas, const Pick &pick, uint32_t seed);

} // namespace

void matrix(Canvas &canvas, const Material &material, const Scale &scale, uint32_t seed)
{
	const Pick pick = picks(material);
	const int m = canvas.m;
	const float g = std::clamp(scale.grain(material.grain), 0.6f, m / 2.f);
	switch (material.fabric) {
	case Fabric::Glassy: return glass(canvas, pick, seed);
	case Fabric::Loose: return loose(canvas, pick, g, seed);
	case Fabric::Fibrous: return fibrous(canvas, pick, seed);
	case Fabric::Fired: return fired(canvas, pick, seed);
	case Fabric::Metal: return metal(canvas, pick, seed);
	case Fabric::Clear: return clear(canvas, pick, seed);
	case Fabric::Vesicular: return vesicular(canvas, pick, g, seed);
	default: break;
	}
	const int c = std::clamp((int)std::lround(m / g), 1, m);
	// foliated grains lie flat: fewer across than down
	const int cx = material.fabric == Fabric::Foliated ? std::max(1, c / 3) : c;
	const int cy = c;
	const bool clastic = material.fabric == Fabric::Clastic;
	// grains finer than a pixel of the tile are seen as their blend, not one by one
	const float fine = std::clamp(1 - g / (2.f * scale.per_px), 0.f, 0.85f);
	const Rgb cement = colours::scale(pick.mean, 0.82f);
	for (int y = 0; y < m; y++)
		for (int x = 0; x < m; x++) {
			const Near n = nearest(x + 0.5f, y + 0.5f, cx, cy, m, seed);
			const uint32_t cell = noise::hash(n.i, n.j, seed, 1);
			float u = noise::unit(cell);
			if (material.fabric == Fabric::Banded || material.fabric == Fabric::Foliated) {
				// light and dark sorted into bands, wavy across the tile
				const float bands = material.fabric == Fabric::Banded ? 2.f : 5.f;
				const float warp = noise::periodic(x * 4.f / m, y * 4.f / m, 4, seed + 7) - 0.5f;
				const float b = 0.5f + 0.5f * std::sin(2 * std::numbers::pi_v<float> * ((y + 0.5f) / m * bands + warp * 0.6f));
				u = std::clamp(u * 0.5f + b * 0.5f, 0.f, 0.999f);
			}
			const Mineral &min = pick.at(u);
			Rgb col = colours::vary(colours::rgb(min.colour), min.vary, cell);
			// a clear grain shows the rock behind it, darker
			col = colours::mix(col, colours::scale(pick.mean, 0.7f), min.clarity * 0.35f);
			col = colours::mix(col, colours::vary(pick.mean, 0.05f, cell), fine);
			const float edge = std::min(1.f, (n.f2 - n.f1) * 2.5f);
			float h = min.relief * edge;
			const int p = canvas.at(x, y);
			if (clastic && n.f2 - n.f1 < 0.18f) {
				col = colours::vary(cement, 0.08f, noise::hash(x, y, seed, 2));
				h = 0;
			}
			if (min.lustre == Lustre::Earthy || min.lustre == Lustre::Dull)
				col = colours::vary(col, 0.06f, noise::hash(x, y, seed, 3));
			canvas.colour[p] = col;
			canvas.height[p] = h;
			canvas.gloss[p] = shine(min.lustre).gloss * edge;
		}
}

const Mineral &Pick::at(float u) const
{
	for (size_t k = 0; k + 1 < minerals.size(); k++)
		if (u < upto[k])
			return *minerals[k];
	return *minerals.back();
}

Rgb Pick::blend(float power) const
{
	Rgb c;
	float weight = 0;
	for (size_t k = 0; k < minerals.size(); k++) {
		const float w = volume[k] * std::pow(minerals[k]->tint, power);
		const Rgb m = colours::rgb(minerals[k]->colour);
		c = { c.r + m.r * w, c.g + m.g * w, c.b + m.b * w };
		weight += w;
	}
	return colours::scale(c, 1 / weight);
}

Pick picks(const Material &material)
{
	Pick p;
	std::vector<const Material::Part *> parts;
	for (const Material::Part &part : material.matrix)
		parts.push_back(&part);
	std::sort(parts.begin(), parts.end(), [](const Material::Part *a, const Material::Part *b) {
		return colours::luma(colours::rgb(a->mineral.colour)) < colours::luma(colours::rgb(b->mineral.colour));
	});
	float total = 0;
	for (const Material::Part *part : parts)
		total += part->share / part->mineral.density;
	float run = 0, weight = 0;
	for (const Material::Part *part : parts) {
		const float v = part->share / part->mineral.density / total;
		run += v;
		p.minerals.push_back(&part->mineral);
		p.upto.push_back(run);
		p.volume.push_back(v);
		const Rgb c = colours::rgb(part->mineral.colour);
		const float w = v * part->mineral.tint;
		p.mean = { p.mean.r + c.r * w, p.mean.g + c.g * w, p.mean.b + c.b * w };
		weight += w;
	}
	p.mean = colours::scale(p.mean, 1 / weight);
	return p;
}

namespace {

Near nearest(float x, float y, int cx, int cy, int m, uint32_t seed)
{
	// in cell units, so a stretched grid gives stretched grains
	const float u = x * cx / m, v = y * cy / m;
	const int i0 = (int)std::floor(u), j0 = (int)std::floor(v);
	Near n{ 0, 0, 1e9f, 1e9f };
	for (int dj = -1; dj <= 1; dj++)
		for (int di = -1; di <= 1; di++) {
			const int i = i0 + di, j = j0 + dj;
			const int wi = ((i % cx) + cx) % cx, wj = ((j % cy) + cy) % cy;
			const uint32_t h = noise::hash(wi, wj, seed);
			const float px = i + 0.1f + 0.8f * noise::unit(h), py = j + 0.1f + 0.8f * noise::unit(h * 7u + 3);
			const float d = std::hypot(px - u, py - v);
			if (d < n.f1) {
				n.f2 = n.f1;
				n.f1 = d;
				n.i = wi;
				n.j = wj;
			} else if (d < n.f2) {
				n.f2 = d;
			}
		}
	return n;
}

// Glass: no grains, a smooth wander of its colour and the curved shells it breaks in
void glass(Canvas &canvas, const Pick &pick, uint32_t seed)
{
	const int m = canvas.m;
	const float clarity = pick.minerals.empty() ? 0.f : pick.minerals.back()->clarity;
	const Rgb body = pick.blend(3);
	for (int y = 0; y < m; y++)
		for (int x = 0; x < m; x++) {
			const float a = noise::periodic(x * 3.f / m, y * 3.f / m, 3, seed);
			const float b = noise::periodic(x * 6.f / m, y * 6.f / m, 6, seed + 1);
			const float shell = a * 3 + b * 0.8f;
			const float ridge = 1 - std::min(1.f, std::fabs(shell - std::round(shell)) * 6);
			const int p = canvas.at(x, y);
			canvas.colour[p] = colours::scale(body, 0.85f + 0.3f * a - 0.25f * clarity * b);
			canvas.height[p] = 0.4f * (shell - std::floor(shell));
			canvas.gloss[p] = 0.7f;
			canvas.spot[p] = ridge * 0.25f;
		}
}

} // namespace

} // namespace look::detail
