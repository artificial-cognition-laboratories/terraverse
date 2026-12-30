// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/sim/machines/workshop/footing.h"
#include "library/universe/matter/fill/fill.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"

namespace workshop {

static_assert(navigate::SPAN == MAP_BLOCKSIZE, "a chunk is a map block");

namespace {

// Water lying lower than this in a node's open space is waded, not swum: a body's in it from half a node up.
constexpr float WADED = 0.5f;

u16 flagsOf(const ContentFeatures &f)
{
	using navigate::Cell;
	u16 is = 0;
	if (f.climbable)
		is |= Cell::CLIMB;
	if (f.damage_per_second > 0)
		is |= Cell::HARM;
	else if (f.liquid_move_physics)
		is |= Cell::WATER;
	if (f.swings != ContentFeatures::Swings::NO || !f.toggles.empty())
		is |= Cell::DOOR;
	if (f.drawtype == NDT_NORMAL && !f.light_propagates)
		is |= Cell::OPAQUE;
	return is;
}

} // namespace

std::optional<Footing> Footing::take(Map &map, v3s16 block)
{
	std::optional<GroundSnapshot> ground = GroundSnapshot::take(map, block);
	if (!ground)
		return std::nullopt;
	MapBlock &own = *map.getBlockNoCreateNoEx(block); // (it was there a line ago)
	std::vector<MapNode> nodes(navigate::SPAN * navigate::SPAN * navigate::SPAN);
	for (s16 z = 0; z < MAP_BLOCKSIZE; z++)
		for (s16 y = 0; y < MAP_BLOCKSIZE; y++)
			for (s16 x = 0; x < MAP_BLOCKSIZE; x++)
				nodes[navigate::Chunk::index(x, y, z)] = own.getNodeNoCheck(v3s16(x, y, z));
	std::vector<int> filled;
	own.m_fills.each([&](v3s16 rel, const fill::Fill &f) {
		if (f.amount >= WADED * fill::FULL)
			filled.push_back(navigate::Chunk::index(rel.X, rel.Y, rel.Z));
	});
	return Footing(std::move(*ground), std::move(nodes), std::move(filled));
}

navigate::Chunk Footing::cells(const NodeDefManager &ndef, const planet::Atlas *atlas) const
{
	navigate::Reader reader;
	const content_t seam = ndef.getId("core:seam"); // crossed, as it's open to the body
	for (int z = 0; z < MAP_BLOCKSIZE; z++)
		for (int y = 0; y < MAP_BLOCKSIZE; y++)
			for (int x = 0; x < MAP_BLOCKSIZE; x++) {
				const MapNode &n = m_nodes[navigate::Chunk::index(x, y, z)];
				const ContentFeatures &f = ndef.get(n);
				reader.node(x, y, z, n.getContent(), flagsOf(f), f.walkable && n.getContent() != seam);
			}
	const physics::GroundParts parts = m_ground.parts(&ndef, atlas, Seam::Open);
	for (const aabb3f &box : parts.boxes)
		reader.box(box);
	for (const auto &solid : parts.solids)
		reader.hull(solid.at, solid.points);
	navigate::Chunk out = reader.done();
	// where a planet's grid ends: what's past it is another's, and can't be known from here
	for (int i = 0; i < (int)out.cells.size(); i++)
		if (m_nodes[i].getContent() == seam)
			out.cells[i] = navigate::Cell{ .what = seam, .is = navigate::Cell::KNOWN | navigate::Cell::EDGE };
	for (const int i : m_filled)
		out.cells[i].is |= navigate::Cell::WATER;
	return out;
}

} // namespace workshop
