// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/place.h"
#include "library/world/planet/atlas.h"
#include "src/client/render/map/mesh/mapblock_mesh.h"
#include "src/server/world/run/ground/ground.h"
#include "src/shared/base/constants.h"
#include "src/shared/map/block/mapblock.h"
#include "src/shared/util/math/numeric.h"
#include <algorithm>

namespace plants {

namespace {

const int LIGHT_SAMPLES = 4; // nodes up a plant its light's the brightest of
const int CROWN_UP = 12;     // nodes: how far up a crown those are (its own height's not known till it's meshed)
const float SUNK = 1.f / 16; // nodes a small plant's stem stands into the ground: never a gap under it
// Where under a plant its floor's read, of its node (0..1 each way): round its middle, the lowest of them
const float UNDER[][2] = { { 0.5f, 0.5f }, { 0.35f, 0.35f }, { 0.65f, 0.35f }, { 0.35f, 0.65f }, { 0.65f, 0.65f } };

core::matrix4 standing(const sprig::Sprig &s, float floor);

} // namespace

std::vector<Standing> Place::block(v3s16 bp, const std::vector<std::pair<v3s16, sprig::Sprig>> &plants, const blocks::Around &around) const
{
	std::vector<Standing> out;
	out.reserve(plants.size());
	for (const auto &[rel, s] : plants) {
		const v3s16 foot = bp * MAP_BLOCKSIZE + rel;
		// its node in its block's mesh coordinates: an atlas's (on the planet), or the block's own
		core::matrix4 node;
		if (o.atlas) {
			const std::optional<core::matrix4> f = frame(foot);
			if (!f)
				continue;
			node = *f;
		} else {
			node.setScale(BS);
			node.setTranslation(intToFloat(rel, BS));
		}
		// (a tree's crown stands on its levelled node's face; a small plant on the ground as it's drawn)
		const float floor = s.crown() ? 0 : floorOf(around, foot, s);
		out.push_back(Standing{ bp, foot, s, lightOf(around, foot, s.crown() ? CROWN_UP : 1), node * standing(s, floor) });
	}
	return out;
}

// Its node's axes and corner on the planet, as its block's mesh is bent (AtlasView::frame, from the atlas itself:
// it's shared between threads)
std::optional<core::matrix4> Place::frame(v3s16 node) const
{
	const v3s16 bp = getNodeBlockPos(node);
	const std::optional<planet::Atlas::BlockChart> c = o.atlas->blockChart({ bp.X, bp.Y, bp.Z });
	if (!c)
		return std::nullopt;
	const auto at = [&](f32 x, f32 y, f32 z) {
		const terragen::Atlas::Vec q = o.atlas->onPlanet(*c, node.X + x, node.Y + y, node.Z + z);
		return v3f((f32)q.x * BS, (f32)q.y * BS, (f32)q.z * BS);
	};
	const v3f origin = at(0, 0, 0), x = at(1, 0, 0) - origin, y = at(0, 1, 0) - origin, z = at(0, 0, 1) - origin;
	core::matrix4 m;
	m[0] = x.X; m[1] = x.Y; m[2] = x.Z;
	m[4] = y.X; m[5] = y.Y; m[6] = y.Z;
	m[8] = z.X; m[9] = z.Y; m[10] = z.Z;
	m.setTranslation(origin);
	return m;
}

// The brightest of a few nodes up it, `up` nodes at most: as an object's light, encoded.
video::SColor Place::lightOf(const blocks::Around &around, v3s16 foot, int up) const
{
	u16 best = 0;
	u8 brightest = 0;
	for (int k = 0; k < LIGHT_SAMPLES; k++) {
		const MapNode n = around.node(foot + v3s16(0, (s16)(up * k / (LIGHT_SAMPLES - 1)), 0));
		if (n.getContent() == CONTENT_IGNORE)
			continue;
		const u16 light = getInteriorLight(n, 0, o.ndef);
		const u8 bright = std::max(light & 0xFF, light >> 8);
		if (bright >= brightest) {
			brightest = bright;
			best = light;
		}
	}
	return encode_light(best, 0);
}

// The ground drawn under a small plant's middle, the lowest of a few points round it, as nodes over its foot node's
// floor, sunk a sixteenth; its sprig's rise where the ground there isn't smoothed (a cut, a whole block).
float Place::floorOf(const blocks::Around &around, v3s16 foot, const sprig::Sprig &s) const
{
	float floor = s.rise() / 16.f;
	const v3s16 under = foot - v3s16(0, 1, 0);
	// as Map::groundTop, from what's held
	std::optional<ground::Top> top;
	if (!around.shape(under) && !around.shape(foot)) {
		const auto get = [&](v3s16 q) { return ground::seen(around.node(q), around.shape(q)); };
		const auto cube = [&](v3s16 q) { return o.atlas && o.atlas->cut({ q.X, q.Y, q.Z }).has_value(); };
		const auto rise = [&](v3s16 q) { return around.rise(q); };
		top = ground::Ground(*o.ndef).top(get, cube, rise, under);
	}
	if (top && top->below == 0) {
		floor = 1e9f;
		for (const auto &at : UNDER)
			floor = std::min(floor, top->height(at[0], at[1]) - 1);
	}
	return floor - SUNK;
}

namespace {

// From its mesh (blocks from its foot's floor, before it's turned) to node units round its foot node's centre:
// mirrored, then turned a quarter at a time ((x, z) → (−z, x)), on its floor (nodes over its foot node's floor)
core::matrix4 standing(const sprig::Sprig &s, float floor)
{
	const auto turned = [&](v3f c) {
		if (s.mirror())
			c.X = -c.X;
		for (int k = 0; k < s.turn(); k++)
			c = v3f(-c.Z, c.Y, c.X);
		return c;
	};
	const v3f x = turned({ 1, 0, 0 }), y = turned({ 0, 1, 0 }), z = turned({ 0, 0, 1 });
	core::matrix4 m;
	m[0] = x.X; m[1] = x.Y; m[2] = x.Z;
	m[4] = y.X; m[5] = y.Y; m[6] = y.Z;
	m[8] = z.X; m[9] = z.Y; m[10] = z.Z;
	m.setTranslation(v3f(0, -0.5f + floor, 0));
	return m;
}

} // namespace

} // namespace plants
