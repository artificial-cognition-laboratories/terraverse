// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/mesh/spots.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/game/crops/crops.h"

namespace spots {

// A stage's height (sixteenths) as it's drawn, blocks: whole quarters, one at least
float tallOf(int sixteenths)
{
	return std::max(1, (sixteenths + 2) / 4) * 0.25f;
}

namespace {

std::array<v3f, 4> quad(float half, float tall, float degrees);

} // namespace

std::vector<Sprite> of(const std::vector<std::pair<v3s16, plot::Plot>> &plots, const crops::Crops &crops, u32 now,
		std::optional<content_t> tilled)
{
	std::vector<Sprite> out;
	for (const auto &[ground, plot] : plots)
		for (int i = 0; i < plot::SPOTS; i++) {
			if (tilled && plot.isTilled(i)) { // (its soil a hair over the ground, a spot across)
				const float h = BS / plot::SIDE / 2, y = BS / 64;
				out.push_back({ ground, plot::spotX(i), plot::spotZ(i), *tilled,
					{ { v3f(-h, y, h), v3f(h, y, h), v3f(h, y, -h), v3f(-h, y, -h) } } });
			}
			const plot::Spot &s = plot.spots[i];
			const crops::Plant *plant = crops.of(s);
			if (!plant)
				continue;
			// (2026-12-22) in its cell of the quarter grid, filling it, crossed square to it, its height whole quarters;
			// a plant over several spots drawn once
			const int cells = plot::cellsOf(plant->width);
			if (!plot::draws(i, cells, [&](int k) { return crops.of(plot.spots[k]) == plant; }))
				continue;
			const plot::Cell c = plot::cellOf(i, cells);
			const crops::Stage &stage = plant->stages[crops.stage(s, now)];
			// (crossed corner to corner: it fills its cell, and never leaves it)
			const float half = c.size * BS * 0.70710678f, tall = tallOf(stage.height) * BS;
			const u32 where = (u32)ground.X * 73856093u ^ (u32)ground.Z * 19349663u ^ (u32)ground.Y * 83492791u ^ (u32)i * 2654435761u;
			out.push_back({ ground, c.u + c.size / 2, c.v + c.size / 2, stage.pick(where ^ (where >> 13)), { quad(half, tall, 45), quad(half, tall, -45) } });
		}
	return out;
}

namespace {

// A sprite's quad, standing on its foot: its top two corners first, as plantlike draws them
std::array<v3f, 4> quad(float half, float tall, float degrees)
{
	std::array<v3f, 4> q = { v3f(-half, tall, 0), v3f(half, tall, 0), v3f(half, 0, 0), v3f(-half, 0, 0) };
	for (v3f &c : q)
		c.rotateXZBy(degrees);
	return q;
}

} // namespace

} // namespace spots
