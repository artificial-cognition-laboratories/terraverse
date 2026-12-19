// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/field/hands.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/map/raycast.h"
#include "src/engine/platform/util/math/numeric.h"
#include <cmath>

namespace field {

namespace {

// A plant's outline, of its sprite's width (the sprite's mostly air at its edges)
const float SNUG = 0.7f;
// The least an outline stands (sixteenths): a seedling's still found
const int LEAST = 3;
// BS an outline stands off
const float OUTLINE = 0.002f * BS;

// Where the ground of node p stands (blocks, its top), its natural ground's rise if it has one
float topOf(Map &map, v3s16 p);

} // namespace

std::optional<Hands::Aimed> Hands::aim(const core::line3d<f32> &shootline, const PointedThing &found, const std::string &held)
{
	m_aimed.reset();
	const std::shared_ptr<const crops::Crops> table = o.client->growth().crops();
	const float length = shootline.getLength();
	if (!table || length <= 0)
		return std::nullopt;
	Map &map = o.client->getEnv().getMap();
	float before = found.type == POINTEDTHING_NOTHING ? length : std::sqrt(found.distanceSq);
	std::optional<Aimed> best;
	// every plot in the blocks the shootline crosses
	const v3f lo(std::min(shootline.start.X, shootline.end.X), std::min(shootline.start.Y, shootline.end.Y) - BS,
			std::min(shootline.start.Z, shootline.end.Z));
	const v3f hi(std::max(shootline.start.X, shootline.end.X), std::max(shootline.start.Y, shootline.end.Y),
			std::max(shootline.start.Z, shootline.end.Z));
	const v3s16 blo = getNodeBlockPos(floatToInt(lo, BS)), bhi = getNodeBlockPos(floatToInt(hi, BS));
	const u32 now = crops::Crops::now(o.client->getEnv());
	for (s16 bz = blo.Z; bz <= bhi.Z; bz++)
	for (s16 by = blo.Y; by <= bhi.Y; by++)
	for (s16 bx = blo.X; bx <= bhi.X; bx++) {
		const MapBlock *block = map.getBlockNoCreateNoEx(v3s16(bx, by, bz));
		if (!block)
			continue;
		block->m_plots.each([&](v3s16 rel, const plot::Plot &plot) {
			const v3s16 ground = v3s16(bx, by, bz) * MAP_BLOCKSIZE + rel;
			const float top = topOf(map, ground);
			for (int i = 0; i < plot::SPOTS; i++) {
				const crops::Plant *plant = table->of(plot.spots[i]);
				if (!plant)
					continue;
				const crops::Stage &stage = plant->stages[table->stage(plot.spots[i], now)];
				const float half = plant->width * SNUG / 2;
				const v3f mid(ground.X - 0.5f + plot::spotX(i), top, ground.Z - 0.5f + plot::spotZ(i));
				const aabb3f box(v3f(mid.X - half, top, mid.Z - half) * BS,
						v3f(mid.X + half, top + std::max<int>(stage.height, LEAST) / 16.f, mid.Z + half) * BS);
				v3f at;
				v3f normal;
				if (!boxLineCollision(box, shootline.start, shootline.getVector(), &at, &normal))
					continue;
				const f32 t = at.getDistanceFrom(shootline.start);
				if (t >= before)
					continue;
				before = t;
				const v3s16 stand = ground + v3s16(0, 1, 0);
				const v3f origin = intToFloat(stand, BS);
				best = Aimed{ PointedThing(stand, stand, stand, at, v3f(0, 1, 0), 0, t * t, PointabilityType::POINTABLE),
					aabb3f(box.MinEdge - origin - v3f(OUTLINE), box.MaxEdge - origin + v3f(OUTLINE)) };
				m_aimed = Spot{ ground, i, Verb::Break };
			}
		});
	}
	if (best)
		return best;
	// a seed held: the empty spot on the ground top looked at
	if (!table->sownBy(held) || found.type != POINTEDTHING_NODE || found.intersection_normal != v3f(0, 1, 0))
		return std::nullopt;
	const v3s16 ground = found.node_undersurface;
	const v3f at = found.intersection_point / BS;
	const int spot = plot::spotAt(at.X - (ground.X - 0.5f), at.Z - (ground.Z - 0.5f));
	if (const MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(ground)))
		if (const plot::Plot *plot = block->m_plots.get(ground - getNodeBlockPos(ground) * MAP_BLOCKSIZE); plot && !plot->spots[spot].empty())
			return std::nullopt;
	const float top = topOf(map, ground), side = 1.f / plot::SIDE;
	const v3f corner(ground.X - 0.5f + (spot % plot::SIDE) * side, top, ground.Z - 0.5f + (spot / plot::SIDE) * side);
	const v3f origin = intToFloat(ground, BS);
	m_aimed = Spot{ ground, spot, Verb::Sow };
	return Aimed{ found, aabb3f(corner * BS - origin - v3f(OUTLINE),
			(corner + v3f(side, 1 / 16.f, side)) * BS - origin + v3f(OUTLINE)) };
}

bool Hands::press(bool dig, bool place)
{
	if (!m_aimed)
		return false;
	if (m_aimed->verb == Verb::Break && dig)
		o.client->sendSpot(m_aimed->ground, m_aimed->spot, (u8)Verb::Break);
	else if (m_aimed->verb == Verb::Sow && place)
		o.client->sendSpot(m_aimed->ground, m_aimed->spot, (u8)Verb::Sow);
	else
		return m_aimed->verb == Verb::Break; // (a plant aimed at isn't dug through, or placed on)
	return true;
}

namespace {

float topOf(Map &map, v3s16 p)
{
	const v3s16 bp = getNodeBlockPos(p);
	const MapBlock *block = map.getBlockNoCreateNoEx(bp);
	const std::optional<int> rise = block ? block->m_rises.get(p - bp * MAP_BLOCKSIZE) : std::nullopt;
	return p.Y + 0.5f + (rise ? *rise / 16.f : 0);
}

} // namespace

} // namespace field
