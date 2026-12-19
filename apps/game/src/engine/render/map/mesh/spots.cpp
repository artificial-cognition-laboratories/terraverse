// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/render/map/mesh/spots.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/game/crops/crops.h"

namespace spots {

namespace {

// How far a sprite's middle wanders from its spot's (of a block), and how far it's turned (degrees)
const float WANDER = 0.05f, TURN = 40;

u32 rollOf(v3s16 p, int spot);
std::array<v3f, 4> quad(float half, float tall, float degrees);

} // namespace

std::vector<Sprite> of(const std::vector<std::pair<v3s16, plot::Plot>> &plots, const crops::Crops &crops, u32 now)
{
	std::vector<Sprite> out;
	for (const auto &[ground, plot] : plots)
		for (int i = 0; i < plot::SPOTS; i++) {
			const plot::Spot &s = plot.spots[i];
			const crops::Plant *plant = crops.of(s);
			if (!plant)
				continue;
			const crops::Stage &stage = plant->stages[crops.stage(s, now)];
			const u32 roll = rollOf(ground, i);
			const float dx = ((roll & 0xff) / 255.f - 0.5f) * 2 * WANDER, dz = (((roll >> 8) & 0xff) / 255.f - 0.5f) * 2 * WANDER;
			const float turn = ((roll >> 16) & 0xff) / 255.f * TURN;
			const float half = plant->width * BS / 2, tall = stage.height / 16.f * BS;
			out.push_back({ ground, plot::spotX(i) + dx, plot::spotZ(i) + dz, stage.content,
				{ quad(half, tall, 45 + turn), quad(half, tall, -45 + turn) } });
		}
	return out;
}

namespace {

u32 rollOf(v3s16 p, int spot)
{
	u32 h = (u32)(p.X * 73856093) ^ (u32)(p.Y * 19349663) ^ (u32)(p.Z * 83492791) ^ (u32)(spot * 2654435761u);
	h ^= h >> 13;
	h *= 0x5bd1e995u;
	h ^= h >> 15;
	return h;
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
