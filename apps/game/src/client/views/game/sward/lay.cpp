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
const float TALLER = 0.15f;    // how much taller or shorter than its sward a tuft stands, each way

u32 roll(v3s16 at, int k);
core::matrix4 tuftAt(float x, float y, float z, float turn, float tall);

} // namespace

Lay::Lay(Opts o) :
	o(o),
	m_place({ /*ndef*/ o.ndef, /*atlas*/ o.atlas })
{}

std::vector<Tuft> Lay::block(v3s16 bp, const std::vector<std::pair<v3s16, Sward>> &swards, const blocks::Around &around) const
{
	std::vector<Tuft> out;
	for (const auto &[rel, s] : swards) {
		const v3s16 ground = bp * MAP_BLOCKSIZE + rel, foot = ground + v3s16(0, 1, 0);
		// (a block set on it, or water over it: it's under that)
		const MapNode over = around.node(foot);
		if (over.getContent() == CONTENT_IGNORE || o.ndef->get(over).walkable || o.ndef->get(over).liquid_type != LIQUID_NONE)
			continue;
		const std::optional<core::matrix4> node = m_place.frame(bp, foot);
		if (!node)
			continue;
		// as many as it's thick (a half-thick sward most of the most: the ground under it is hidden well before it's
		// thickest), the last by a roll of where it is (so a thinning field thins smoothly)
		const float r = (roll(ground, -1) & 0xffff) / 65536.f;
		const int n = std::min(MOST, (int)(MOST * std::sqrt(s.density / 255.f) + r));
		if (n == 0)
			continue;
		const std::optional<ground::Top> top = m_place.top(around, ground);
		const video::SColor light = m_place.lightOf(around, foot, 1);
		for (int k = 0; k < n; k++) {
			const u32 h = roll(ground, k);
			// where in its node (its middle the node's), its floor the ground's there (over its foot node's floor)
			const float u = ((h & 0xff) + 0.5f) / 256.f, v = (((h >> 8) & 0xff) + 0.5f) / 256.f;
			const float floor = top && top->below == 0 ? top->height(u, v) - 1 : 0;
			const float turn = (float)((h >> 16) & 0xff) / 256.f * 6.2831853f;
			// (its mesh is grown as tall as its grass grows here: each tuft a little taller or shorter than that)
			const float tall = 1 + TALLER * (((h >> 24) & 0xff) / 127.5f - 1);
			out.push_back(Tuft{ *node * tuftAt(u - 0.5f, floor - 0.5f - SUNK, v - 0.5f, turn, tall), s.forest, s.id, light,
				(float)k / (float)MOST + (float)(roll(ground, k + MOST) & 0xff) / (256.f * MOST) });
		}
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

// A tuft's mesh (blocks from its foot, y up) to node units round its foot node's centre: turned about its foot, `tall`
// times its mesh's height
core::matrix4 tuftAt(float x, float y, float z, float turn, float tall)
{
	core::matrix4 m;
	const float c = std::cos(turn), s = std::sin(turn);
	m[0] = c; m[2] = -s;
	m[4] = 0; m[5] = tall; m[6] = 0;
	m[8] = s; m[10] = c;
	m.setTranslation(v3f(x, y, z));
	return m;
}

} // namespace

} // namespace sward
