// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/sward/lay.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include <algorithm>
#include <cmath>

namespace sward {

namespace {

const float SUNK = 1.f / 32;   // nodes a tuft's foot stands into the ground: never a gap under it
const float SIZES[] = { 0.25f, 0.5f, 1.f }; // blocks: the cells a plant takes, the game's sizes
const float TALLER = 0.6f;     // how far either way of its grass's height a cell's size is rolled, before it's one of SIZES

u32 roll(v3s16 at, int k);
float nearest(float size); // of the sizes a plant's cell is (SIZES), the nearest
core::matrix4 tuftAt(float x, float y, float z, float turn);
core::matrix4 herbAt(const Herb &h, u32 roll);

} // namespace

Lay::Lay(Opts o) :
	o(o),
	m_place({ .ndef = o.ndef, .atlas = o.atlas })
{}

std::vector<Tuft> Lay::block(v3s16 bp, const std::vector<Ground> &swards, const blocks::Around &around) const
{
	std::vector<Tuft> out;
	for (const Ground &g : swards) {
		const v3s16 &rel = g.rel;
		const Sward &s = g.sward;
		const v3s16 ground = bp * MAP_BLOCKSIZE + rel, foot = ground + v3s16(0, 1, 0);
		// (a block set on it, or water over it: it's under that)
		const MapNode over = around.node(foot);
		if (over.getContent() == CONTENT_IGNORE || o.ndef->get(over).walkable || o.ndef->get(over).liquid_type != LIQUID_NONE)
			continue;
		const std::optional<core::matrix4> node = m_place.frame(bp, foot);
		if (!node)
			continue;
		// a slot's taken where its roll is under how thick it stands (a half-thick sward most of them: the ground
		// under it is hidden well before it's thickest), so a thinning field loses them one by one
		const float thick = std::sqrt(s.density / 255.f);
		if (thick <= 0)
			continue;
		const std::optional<ground::Top> top = m_place.top(around, ground);
		const video::SColor light = m_place.lightOf(around, foot, 1);
		const float tall = s.height / 16.f; // blocks: how tall its grass grows here
		// the size a cell's plant wants: its grass's height give or take, rolled for the cell
		const auto wants = [&](u32 h) { return tall * (1 + TALLER * (((h >> 24) & 0xff) / 127.5f - 1)); };
		// the cell a small plant stands in here (none: it's all grass's)
		std::optional<plants::cells::Cell> held;
		if (g.plant && !g.plant->crown())
			held = plants::cells::of(foot, plants::cells::nearest(plants::cells::natural(o.forests, *g.plant)));
		const auto open = [&](float u, float v, float size) { return !held || !held->overlaps({ u, v, size }); };
		// one plant in a cell `size` blocks across, its corner (u, v) in the node, if its roll takes it and it's free
		const auto plant = [&](float u, float v, float size, int k) {
			if (!open(u, v, size))
				return;
			const u32 h = roll(ground, k);
			const float take = (h & 0xffff) / 65536.f;
			if (take >= thick)
				return;
			const float x = u + size / 2, z = v + size / 2; // its cell's middle; its floor the ground's there
			const float floor = top && top->below == 0 ? top->height(x, z) - 1 : 0;
			const float turn = (float)((h >> 16) & 3) * 1.5707963f; // squared to the grid
			// (its mesh is a block at most, every way: as big as its cell. The slots taken last thin first, far off)
			// (its cell across, its height the grass's here, rolled, in whole quarters: plants::cells::tall)
			const float height = plants::cells::tall(wants(h));
			// (its mesh made for its box, cells::tuftId: only turned and set at its cell's middle)
			out.push_back(Tuft{ *node * tuftAt(x - 0.5f, floor - 0.5f - SUNK, z - 0.5f, turn), s.forest,
				plants::cells::tuftId(s.id, size, height), light,
				take / thick });
		};
		// the node one plant a block across, or four quarters; each quarter one a half across, or four a quarter
		// (2026-12-22: the game's sizes; each plant its own cell, so none overlaps the next)
		if (nearest(wants(roll(ground, 100))) == 1.f && open(0, 0, 1)) {
			plant(0, 0, 1, 0);
			continue;
		}
		for (int q = 0; q < 4; q++) {
			const float qu = (q % 2) * 0.5f, qv = (q / 2) * 0.5f;
			if (nearest(wants(roll(ground, 101 + q))) >= 0.5f && open(qu, qv, 0.5f)) {
				plant(qu, qv, 0.5f, 1 + q);
				continue;
			}
			for (int c = 0; c < 4; c++)
				plant(qu + (c % 2) * 0.25f, qv + (c / 2) * 0.25f, 0.25f, 5 + q * 4 + c);
		}
	}
	return out;
}

std::vector<Tuft> Lay::herbs(v3s16 bp, const std::vector<Herb> &herbs, const blocks::Around &around) const
{
	std::vector<Tuft> out;
	out.reserve(herbs.size());
	for (size_t k = 0; k < herbs.size(); k++) {
		const Herb &h = herbs[k];
		const std::optional<core::matrix4> node = m_place.frame(bp, h.stand);
		if (!node)
			continue;
		// (its rank by where it stands and which it is: the same each time its block's laid)
		const u32 r = roll(h.stand, 200 + (int)(h.x * 4) + 4 * (int)(h.z * 4));
		out.push_back(Tuft{ *node * herbAt(h, r), HERBS, h.content, m_place.lightOf(around, h.stand, 1),
			(r & 0xffff) / 65536.f });
	}
	return out;
}

namespace {

u32 roll(v3s16 at, int k)
{
	u32 h = (u32)at.X * 0x27d4eb2du ^ (u32)at.Y * 0x165667b1u ^ (u32)at.Z * 0x9e3779b1u ^ (u32)(k + 7) * 0x85ebca6bu;
	h = (h ^ (h >> 15)) * 0x2c1b3c6du;
	h = (h ^ (h >> 12)) * 0x297a2d39u;
	return h ^ (h >> 15);
}

float nearest(float size)
{
	float best = SIZES[0];
	for (const float t : SIZES)
		if (std::abs(t - size) < std::abs(best - size))
			best = t;
	return best;
}

// A tuft's mesh (blocks from its foot, y up, a block at most every way) to node units round its foot node's centre:
// turned about its foot, `size` times as big every way (its cell's)
core::matrix4 tuftAt(float x, float y, float z, float turn)
{
	core::matrix4 m;
	const float c = std::cos(turn), s = std::sin(turn);
	m[0] = c; m[2] = -s;
	m[4] = 0; m[5] = 1; m[6] = 0;
	m[8] = s; m[10] = c;
	m.setTranslation(v3f(x, y, z));
	return m;
}

// A herb's sprite mesh (Sprites: two quads crossed at ±45°, each 1/√2 either side and a block tall, from its foot) to
// node units round its node's centre: turned as rotateXZBy turns, as wide and tall as it's drawn, its top leant off its
// foot some way by `roll`
core::matrix4 herbAt(const Herb &h, u32 roll)
{
	const float wide = h.half / 0.70710678f;
	const float a = h.turn * core::DEGTORAD, c = std::cos(a), s = std::sin(a);
	const float to = (roll >> 16 & 0xff) / 255.f * 6.2831853f, lean = h.tilt * h.tall * (roll >> 24) / 255.f;
	core::matrix4 m;
	// (columns: x to (c, s), z to (−s, c), as rotateXZBy; then scaled)
	m[0] = c * wide; m[1] = 0; m[2] = s * wide;
	m[4] = std::cos(to) * lean; m[5] = h.tall; m[6] = std::sin(to) * lean;
	m[8] = -s * wide; m[9] = 0; m[10] = c * wide;
	m.setTranslation(v3f(h.x - 0.5f, h.lift - 0.5f, h.z - 0.5f));
	return m;
}

} // namespace

} // namespace sward
