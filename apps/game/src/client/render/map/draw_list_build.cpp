// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/draw_list_build.h"
#include "src/client/render/map/mesh/mapblock_mesh.h"
#include "src/client/views/game/sky/atlas_view.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/block/mapsector.h"
#include "src/engine/platform/base/constants.h"
#include <algorithm>

DrawListBuild::DrawListBuild(Opts o) :
	o(std::move(o))
{
	m_columns.reserve(this->o.sectors.size());
	for (const auto &[at, sector] : this->o.sectors)
		m_columns.push_back(at);
}

DrawListBuild::~DrawListBuild()
{
	for (auto &[pos, block] : m_made.drawlist)
		block->refDrop();
	for (MapBlock *block : m_made.keeplist)
		block->refDrop();
}

bool DrawListBuild::step(std::chrono::steady_clock::time_point until, const Culled &culled)
{
	for (bool first = true; m_next < m_columns.size(); first = false) {
		if (!first && std::chrono::steady_clock::now() >= until)
			return false;
		const auto it = o.sectors.find(m_columns[m_next++]);
		if (it != o.sectors.end()) // (gone since it began: passed by)
			visit(*it->second, culled);
	}
	return true;
}

DrawListBuild::Made DrawListBuild::take(v3s16 camera_block)
{
	for (v3s16 pos : m_shortlist)
		if (MapBlock *block = o.block(pos); block && block->mesh)
			draw(block);
	m_shortlist.clear();
	std::sort(m_made.drawlist.begin(), m_made.drawlist.end(), [&](const auto &a, const auto &b) {
		// far to near (ClientMap::MapBlockComparer)
		const auto da = a.first.getDistanceFromSQ(camera_block), db = b.first.getDistanceFromSQ(camera_block);
		return da > db || (da == db && a.first > b.first);
	});
	Made out = std::move(m_made);
	m_made = Made{};
	return out;
}

// A column's blocks: those in range drawn or kept, as ClientMap's loops culler did all in one go
void DrawListBuild::visit(const MapSector &sector, const Culled &culled)
{
	const v2s16 sp = sector.getPos();
	m_made.loaded += sector.size();
	if (!o.range_all && !o.atlas &&
			(sp.X < o.box_min.X || sp.X > o.box_max.X || sp.Y < o.box_min.Z || sp.Y > o.box_max.Z))
		return;
	// on a planet the flat map's box doesn't say what's in range (a seam brings a far region near), but where the
	// column is seen does: one of its own blocks placed, less the column's height either way of it, clearly past the
	// range, and the column's skipped whole
	if (!o.range_all && o.atlas && !sector.empty()) {
		const auto &blocks = sector.getBlocks();
		s16 low = blocks.begin()->first, high = low;
		for (const auto &entry : blocks) {
			low = std::min(low, entry.first);
			high = std::max(high, entry.first);
		}
		const s16 y = blocks.begin()->first;
		const v3f middle((MAP_BLOCKSIZE * 0.5f - 0.5f) * BS);
		const std::optional<v3f> seen = o.atlas->where(v3s16(sp.X, y, sp.Y), middle);
		const f32 tall = (f32)std::max(y - low, high - y) * MAP_BLOCKSIZE * BS;
		const f32 reach = o.wanted_range * BS + tall + 3 * MAP_BLOCKSIZE * BS;
		if (seen && (*seen + intToFloat(o.camera_offset, BS)).getDistanceFrom(o.camera) > reach)
			return;
	}
	for (const auto &entry : sector.getBlocks()) {
		MapBlock *block = entry.second.get();
		MapBlockMesh *mesh = block->mesh.get();
		const v3s16 block_pos = block->getPos();
		const v3f local = mesh ? mesh->getBoundingSphereCenter() : v3f((MAP_BLOCKSIZE * 0.5f - 0.5f) * BS);
		const f32 radius = mesh ? mesh->getBoundingRadius() : 0.0f;
		v3f centre = intToFloat(block->getPosRelative(), BS) + local;
		if (o.atlas) {
			const std::optional<v3f> seen = o.atlas->where(block_pos, local);
			if (!seen)
				continue;
			centre = *seen + intToFloat(o.camera_offset, BS);
		}
		if (!o.range_all && centre.getDistanceFrom(o.camera) > o.wanted_range * BS + radius)
			continue; // out of range
		block->resetUsageTimer(); // (kept alive while in range)
		m_made.in_range++;
		// the near world's here (once it's been meshed), the far view's past it. A block meshed to nothing keeps no
		// mesh (Client: an empty one's dropped), so it's counted by having been made, not by holding one: by its mesh
		// and isAir alone, a block dug out to air but for a sliver (or sealed rock) waited forever, and the far view's
		// land from before the dig stood in it, its undersides black against the sky (2026-12-24)
		if (o.atlas && (mesh || block->meshes_made > 0 || block->isAir()))
			m_made.coverage.add(block_pos);
		else if (o.atlas)
			m_made.coverage.wait(block_pos);
		// coarse: the list's kept a while, and the camera turns meanwhile
		if (culled(centre, radius + 30.0f * BS)) {
			m_made.frustum_culled++;
			continue;
		}
		if (!o.range_all && o.occluded && o.occluded(block)) {
			m_made.occlusion_culled++;
			continue;
		}
		if (o.grid.cell_size > 1) {
			// (a grid's mesh is its corner block's: added once at the end)
			m_shortlist.emplace(o.grid.getMeshPos(block_pos));
			if (!o.grid.isMeshPos(block_pos) || !mesh)
				keep(block);
		} else if (mesh) {
			draw(block);
		} else {
			keep(block);
		}
	}
}

void DrawListBuild::keep(MapBlock *block)
{
	block->refGrab();
	m_made.keeplist.push_back(block);
}

void DrawListBuild::draw(MapBlock *block)
{
	block->refGrab();
	m_made.drawlist.emplace_back(block->getPos(), block);
}
