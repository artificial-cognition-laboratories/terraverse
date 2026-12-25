// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/field/hands.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/client/render/map/mesh/spots.h"
#include "src/engine/runtime/game/field/clearing.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/map/raycast.h"
#include "src/engine/platform/util/math/numeric.h"
#include <cmath>

namespace field {

namespace {

// BS an outline stands off
const float OUTLINE = 0.002f * BS;
// Blocks over a plot's node its tallest plant may reach (a stage's height is a u8 of sixteenths, its ground up to a block
// over): a ray missing that column misses all of it
const float COLUMN_TALL = spots::tallOf(255) + 1;

// Where the ground of node p stands (blocks, its top), its natural ground's rise if it has one
float topOf(Map &map, v3s16 p);

} // namespace

std::optional<Hands::Aimed> Hands::aim(const core::line3d<f32> &shootline, const PointedThing &found, const std::string &held, int cells)
{
	m_aimed.reset();
	const std::shared_ptr<const crops::Crops> table = o.client->growth().crops();
	const float length = shootline.getLength();
	if (!table || length <= 0)
		return std::nullopt;
	Map &map = o.client->getEnv().getMap();
	// a hoe or a seed held: the cell of the size chosen on the ground top looked at, tilled or sown (2026-12-22)
	const bool hoe = itemgroup_get(o.client->idef()->get(held).groups, "hoe") > 0;
	if (const std::optional<u8> seed = table->sownBy(held); hoe || seed)
		return area(map, found, hoe ? Verb::Till : Verb::Sow,
				seed ? std::max(cells, plot::cellsOf(table->of(plot::Spot{ *seed, 0 })->width)) : cells);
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
			// (the ray must pass its column first: every block it crosses holds thousands of plots in a meadow, and
			// reading each one's ground was most of a frame, 2026-12-23)
			const aabb3f column(v3f(ground.X - 0.5f, ground.Y - 0.5f, ground.Z - 0.5f) * BS,
					v3f(ground.X + 0.5f, ground.Y + 0.5f + COLUMN_TALL, ground.Z + 0.5f) * BS);
			if (!column.intersectsWithLine(shootline))
				return;
			const float top = topOf(map, ground);
			// standing where it's drawn: on the ground as it's drawn at its cell's middle (MapblockMeshGenerator::drawSpots)
			const std::optional<ground::Top> drawn = map.groundTop(ground);
			for (int i = 0; i < plot::SPOTS; i++) {
				const crops::Plant *plant = table->of(plot.spots[i]);
				if (!plant)
					continue;
				const crops::Stage &stage = plant->stages[table->stage(plot.spots[i], now)];
				// its cell, as it's drawn (spots::of): a plant over several spots aimed at by the one that draws it
				const int cells = plot::cellsOf(plant->width);
				if (!plot::draws(i, cells, [&](int k) { return table->of(plot.spots[k]) == plant; }))
					continue;
				const plot::Cell c = plot::cellOf(i, cells);
				const float x0 = ground.X - 0.5f + c.u, z0 = ground.Z - 0.5f + c.v;
				const float foot = drawn ? ground.Y - 0.5f + drawn->height(c.u + c.size / 2, c.v + c.size / 2) : top;
				const aabb3f box(v3f(x0, foot, z0) * BS, v3f(x0 + c.size, foot + spots::tallOf(stage.height), z0 + c.size) * BS);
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
	// a bigger size chosen: the cell round the plant aimed at, or round the spot of the ground looked at if it holds
	// any, all of it broken (2026-12-24)
	if (cells > 1 && best) {
		m_aimed->cells = cells;
		best->box = outline(map, m_aimed->ground, m_aimed->spot, cells, best->pointed.node_undersurface);
		return best;
	}
	if (cells > 1 && found.type == POINTEDTHING_NODE) {
		const v3s16 bp = getNodeBlockPos(found.node_undersurface);
		const MapBlock *block = map.getBlockNoCreateNoEx(bp);
		if (block && block->m_plots.get(found.node_undersurface - bp * MAP_BLOCKSIZE))
			return area(map, found, Verb::Break, cells);
	}
	return best;
}

// The cell `cells` spots across on the ground top looked at (a node's top face), to till or sow: outlined on the
// ground as it's drawn
std::optional<Hands::Aimed> Hands::area(Map &map, const PointedThing &found, Verb verb, int cells)
{
	if (found.type != POINTEDTHING_NODE || found.intersection_normal != v3f(0, 1, 0))
		return std::nullopt;
	const v3s16 ground = found.node_undersurface;
	const v3f at = found.intersection_point / BS;
	const int spot = plot::spotAt(at.X - (ground.X - 0.5f), at.Z - (ground.Z - 0.5f));
	m_aimed = Spot{ ground, spot, verb, cells };
	return Aimed{ found, outline(map, ground, spot, cells, ground) };
}

aabb3f Hands::outline(Map &map, v3s16 ground, int spot, int cells, v3s16 from) const
{
	const plot::Cell c = plot::cellOf(spot, cells);
	const std::optional<ground::Top> drawn = map.groundTop(ground);
	const float top = drawn ? ground.Y - 0.5f + drawn->height(c.u + c.size / 2, c.v + c.size / 2) : topOf(map, ground);
	const v3f corner(ground.X - 0.5f + c.u, top, ground.Z - 0.5f + c.v);
	const v3f origin = intToFloat(from, BS);
	return aabb3f(corner * BS - origin - v3f(OUTLINE), (corner + v3f(c.size, 1 / 16.f, c.size)) * BS - origin + v3f(OUTLINE));
}

bool Hands::press(bool dig, bool place)
{
	if (!dig)
		m_broke.reset();
	if (!m_aimed)
		return dig && m_broke; // a sweep of plants under way never digs the ground it passes over
	const std::pair<v3s16, int> here{ m_aimed->ground, plot::cellOf(m_aimed->spot, m_aimed->cells).first };
	if (m_aimed->verb == Verb::Break && dig) {
		if (m_broke != here) {
			o.client->sendSpot(m_aimed->ground, m_aimed->spot, (u8)Verb::Break, (u8)m_aimed->cells);
			predict(*m_aimed);
		}
		m_broke = here;
	}
	else if ((m_aimed->verb == Verb::Sow || m_aimed->verb == Verb::Till) && place)
		o.client->sendSpot(m_aimed->ground, m_aimed->spot, (u8)m_aimed->verb, (u8)m_aimed->cells);
	else
		return m_aimed->verb == Verb::Break; // (a plant aimed at isn't dug through, or placed on)
	return true;
}

void Hands::predict(const Spot &s)
{
	const std::shared_ptr<const crops::Crops> table = o.client->growth().crops();
	Map &map = o.client->getEnv().getMap();
	const v3s16 bp = getNodeBlockPos(s.ground);
	const MapBlock *block = map.getBlockNoCreateNoEx(bp);
	const plot::Plot *kept = block ? block->m_plots.get(s.ground - bp * MAP_BLOCKSIZE) : nullptr;
	if (!table || !kept)
		return;
	const Cleared c = cleared(*table, *kept, s.spot, s.cells);
	if (c.plants.empty())
		return;
	const v3s16 over = s.ground + v3s16(0, 1, 0);
	o.client->editLatency().predicted(over); // (before the mesh it asks for: edit_latency.h)
	map.setPlot(s.ground, c.plot);
	// only the mesh it stands in draws it (MapblockMeshGenerator::drawSpots): that one, made first
	o.client->addUpdateMeshTask(getNodeBlockPos(over), false, true);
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
