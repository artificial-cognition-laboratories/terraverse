// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/mesh/spots.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/game/crops/crops.h"
#include <algorithm>

namespace spots {

// A stage's height (sixteenths) as it's drawn, blocks: whole quarters, one at least
float tallOf(int sixteenths)
{
	return std::max(1, (sixteenths + 2) / 4) * 0.25f;
}

namespace {

std::array<v3f, 4> quad(float half, float tall, float degrees);

// How far a plant strays from its cell's middle, its size and the upright, by what it is
struct Stray
{
	float turn;   // degrees either way
	float off;    // of its cell, either way
	float taller; // of its height, either way
	float tilt;   // of its height, at most
};
constexpr Stray GRASS{ .turn = 180, .off = 0.5f, .taller = 0.24f, .tilt = 0.16f };
constexpr Stray WILD{ .turn = 180, .off = 0.24f, .taller = 0.14f, .tilt = 0.1f };
constexpr Stray SOWN{ .turn = 14, .off = 0.05f, .taller = 0.07f, .tilt = 0.04f };

// −1..1, from where a plant is and which of its rolls this is
float roll(u32 where, u32 k);

} // namespace

std::vector<Sprite> of(const std::vector<std::pair<v3s16, plot::Plot>> &plots, const crops::Crops &crops, u32 now,
		std::optional<content_t> tilled)
{
	std::vector<Sprite> out;
	for (const auto &[ground, plot] : plots)
		for (int i = 0; i < plot::SPOTS; i++) {
			if (tilled && plot.isTilled(i)) { // (its soil a hair over the ground, a spot across)
				const float h = BS / plot::SIDE / 2, y = BS / 64;
				out.push_back({ ground, plot::spotX(i), plot::spotZ(i), *tilled, 0,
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
			const Stray &stray = plant->family >= 0 ? GRASS : s.sown == plot::WILD ? WILD : SOWN;
			const u32 where = (u32)ground.X * 73856093u ^ (u32)ground.Z * 19349663u ^ (u32)ground.Y * 83492791u ^ (u32)i * 2654435761u;
			// (crossed corner to corner of its cell, or as wide as it's drawn, its leaves over its neighbours')
			const float half = (stage.across > 0 ? stage.across / 2 : c.size * 0.70710678f) * BS;
			const float tall = tallOf(stage.height) * BS * (1 + stray.taller * roll(where, 0));
			const float turn = stray.turn * roll(where, 1);
			// (its foot on its own node still: it stands on that ground)
			const auto at = [&](float corner, u32 k) {
				return std::clamp(corner + c.size * (0.5f + stray.off * roll(where, k)), 0.03f, 0.97f);
			};
			out.push_back({ ground, at(c.u, 2), at(c.v, 3), stage.pick(where ^ (where >> 13)), stray.tilt,
				{ quad(half, tall, turn + 45), quad(half, tall, turn - 45) } });
		}
	return out;
}

namespace {

float roll(u32 where, u32 k)
{
	u32 h = where + k * 0x9e3779b9u;
	h = (h ^ (h >> 16)) * 0x7feb352du;
	h = (h ^ (h >> 15)) * 0x846ca68bu;
	h ^= h >> 16;
	return (float)(h & 0xffff) / 32767.5f - 1;
}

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
