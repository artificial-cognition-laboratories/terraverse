// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// View, drawing its tiles: every tile of a pass in a few calls (2026-12-23, far/batch: a draw a tile was ~2 300 calls
// a frame, ~10 ms of the CPU's). view.cpp sets it up and readies each frame; split at 400 lines.

#include "src/client/views/game/far/view.h"
#include "src/client/views/game/far/batch/batch.h"
#include "src/client/views/game/far/batch/cull.h"
#include "src/client/views/game/far/batch/seen.h"
#include "src/client/views/game/far/batch/pixels.h"
#include "src/client/views/game/far/batch/shapes.h"
#include "src/client/views/game/far/draw_state.h"
#include "src/client/views/game/far/edge.h"
#include "src/client/views/game/far/placed.h"
#include "src/client/views/game/far/tiles/tiles.h"
#include "src/client/render/gputime/gputime.h"
#include "library/platform/trace/trace.h"
#include "src/engine/platform/base/constants.h"
#include <ICameraSceneNode.h>
#include <IVideoDriver.h>
#include <algorithm>
#include <cmath>

namespace far {

namespace {

// A region's tiles of a pass, as drawn: their boxes in one call, their plants in one a side culled
struct Group
{
	int face = 0;
	// what may be discarded (by the near world's columns, the range's end), then what's clear of both: its depth
	// tested before it's shaded (FAR_EARLY)
	struct Calls
	{
		Batch::Call boxes;
		std::array<Batch::Call, 2> crowns; // their own side culled, then a mirrored grid's
	};
	std::array<Calls, 2> calls;
};
enum class Pass { Under, Land, Behind };
// each call's counted name: by its pass, what it draws (its boxes, its crowns) and whether it's tested early
constexpr const char *COUNTED[3][2][2] = {
	{ { "Far: under, boxes", "Far: under, boxes, early" }, { "Far: under, crowns", "Far: under, crowns, early" } },
	{ { "Far: land, boxes", "Far: land, boxes, early" }, { "Far: land, crowns", "Far: land, crowns, early" } },
	{ { "Far: behind, boxes", "Far: behind, boxes, early" }, { "Far: behind, crowns", "Far: behind, crowns, early" } },
};

} // namespace

void View::drawTiles(video::IVideoDriver *driver, scene::ICameraSceneNode &camera)
{
	const std::vector<Tiles::Drawn> behind_tiles = m_tiles->behind(), drawn_tiles = m_tiles->drawn();
	std::vector<Placed> behind, drawn;
	{
		TF_ZONE("Far view: place");
		behind = inSight({ .tiles = behind_tiles, .view = *m_view, .camera = camera, .tiling = m_tiles->tiling() });
		drawn = inSight({ .tiles = drawn_tiles, .view = *m_view, .camera = camera, .tiling = m_tiles->tiling() });
		// by region, nearest first within each (inSight's order kept): a region's tiles are drawn together, under its mask
		const auto byFace = [](const Placed &a, const Placed &b) { return a.tile->key.face < b.tile->key.face; };
		std::stable_sort(behind.begin(), behind.end(), byFace);
		std::stable_sort(drawn.begin(), drawn.end(), byFace);
		trace::count("Far view: tiles [#]", (double)drawn_tiles.size(), trace::Fold::Sum);
		trace::count("Far view: tiles in sight [#]", (double)drawn.size(), trace::Fold::Sum);
		trace::count("Far view: stand-ins in sight [#]", (double)behind.size(), trace::Fold::Sum);
	}

	// each tile's record: what its draws read as theirs (far_tiles.glsl)
	const auto record = [&](const Placed &p) {
		const Drawn &tile = *p.tile;
		const TileKey &key = tile.key;
		FarRecord r;
		r.origin[0] = (float)(((s64)key.x * TILE % 4096 + 4096) % 4096);
		r.origin[1] = (float)(((s64)key.z * TILE % 4096 + 4096) % 4096);
		r.origin[2] = (float)key.level;
		r.origin[3] = (float)key.face;
		if (tile.hole) {
			// the hole in the stand-in's cells: its corner from the stand-in's, its span (doubles: a fine hole's
			// coordinates are large)
			const double cells = std::ldexp(1.0, tile.hole->level - key.level) * TILE;
			const double x0 = tile.hole->x * cells - (double)key.x * TILE, z0 = tile.hole->z * cells - (double)key.z * TILE;
			r.hole[0] = (float)x0;
			r.hole[1] = (float)z0;
			r.hole[2] = (float)(x0 + cells);
			r.hole[3] = (float)(z0 + cells);
		}
		r.cell[0] = (float)key.cell();
		r.cell[1] = m_debug_levels ? (float)key.level : -1.f;
		// smooth from the finest level out (sprint 178), whole, and not a stand-in over a hole (its cells cut out one
		// by one: only boxes have cells of their own); its plants stood on its smooth ground
		r.cell[2] = m_smooth && !tile.hole && tile.boxes && tile.boxes->whole() ? 1.f : 0.f;
		r.grid[0] = key.painted(0);
		r.grid[1] = key.painted(1);
		if (const Mask::Face *f = m_mask->face(key.face)) {
			const terragen::Atlas::Grid &g = m_grids.at(key.face);
			// in double: grid positions are large, their differences small
			r.grid[2] = (float)((double)g.low[0] + (double)key.x * key.span() + 0.5 - (double)f->i0);
			r.grid[3] = (float)((double)g.low[1] + (double)key.z * key.span() + 0.5 - (double)f->j0);
		}
		r.shape[0] = tile.boxes ? (s32)tile.boxes->shape().first : 0;
		r.shape[1] = tile.boxes ? tile.boxes->plants() : -1;
		return r;
	};
	std::array<double, 3> kinds{}; // (the whole tiles' faces batched, by kind: tops, walls, skirts)
	// a tile's land: the smooth grid, its boxes' faces, or a stand-in's under its hole
	const auto land = [&](const Placed &p, u32 slot, const FarRecord &r) {
		const Drawn &tile = *p.tile;
		if (!tile.boxes)
			return;
		if (r.cell[2] > 0.5f)
			m_batch->smooth(slot);
		else if (!tile.hole) {
			for (int k = 0; k < 3; k++)
				kinds[k] += tile.boxes->kinds()[k];
			// (a block at a time: each its own box, what this frame's depth is asked of)
			for (s32 j = 0; j < Boxes::BLOCKS; j++)
				for (s32 i = 0; i < Boxes::BLOCKS; i++)
					m_batch->faces(slot, tile.boxes->block(i, j), tile.boxes->blockBox(i, j));
		} else
			for (const Boxes::Run run : tile.boxes->under(r.hole))
				m_batch->faces(slot, run, tile.boxes->box());
	};
	// a pass's groups: each region's boxes, then its plants by the side culled (none under the near world: there the
	// shader draws land only)
	const auto groups = [&](const std::vector<Placed> &tiles, const std::vector<u32> &slots,
								const std::vector<FarRecord> &records, Pass pass) {
		std::vector<Group> out;
		for (size_t a = 0; a < tiles.size();) {
			size_t b = a;
			while (b < tiles.size() && tiles[b].tile->key.face == tiles[a].tile->key.face)
				b++;
			Group g{ .face = tiles[a].tile->key.face };
			const auto under = [&](size_t i) { return pass != Pass::Under || tiles[i].near <= m_state->cut; };
			const Mask::Face *f = m_mask->face(g.face);
			// clear of every discard: wholly within the range, and the land's pass with no column of the near world's
			// mask under it (a column 16 blocks: the shader's; a column's margin each way), or the pass under the near
			// world, which has no mask, nor plants (2026-12-23: discarding, its stencil was tested late, 2.6 M pixels
			// shaded a frame for 3 000 kept)
			const auto clear = [&](size_t i) {
				if (pass == Pass::Behind || m_debug_mask || tiles[i].far >= m_state->range)
					return false;
				if (!f || pass == Pass::Under)
					return true;
				const float span = (float)(TILE * tiles[i].tile->key.cell());
				const FarRecord &r = records[i];
				const auto apart = [&](float shift, float size) {
					return std::floor((shift + span) / 16.f) + 1.f < 0.f || std::floor(shift / 16.f) - 1.f >= size;
				};
				return apart(r.grid[2], (float)f->width) || apart(r.grid[3], (float)f->height);
			};
			for (int early = 0; early < 2; early++) {
				const auto here = [&](size_t i) { return clear(i) == (early == 1); };
				Group::Calls &c = g.calls[early];
				u32 mark = m_batch->mark();
				for (size_t i = a; i < b; i++)
					if (under(i) && here(i))
						land(tiles[i], slots[i], records[i]);
				c.boxes = m_batch->since(mark);
				if (pass != Pass::Under)
					for (int side = 0; side < 2; side++) {
						mark = m_batch->mark();
						for (size_t i = a; i < b; i++)
							if (here(i) && tiles[i].tile->crowns && tiles[i].mirrored == (side == 1)) {
								const Drawn &t = *tiles[i].tile;
								if (t.quarters)
									for (int k = 0; k < Crowns::BLOCKS; k++)
										m_batch->crowns(slots[i], t.quarters->block(k), t.quarters->blockBox(k));
								else
									m_batch->crowns(slots[i], *t.crowns, t.crowns_box);
							}
						c.crowns[side] = m_batch->since(mark);
					}
			}
			out.push_back(g);
			a = b;
		}
		return out;
	};
	std::vector<Group> under_groups, land_groups, behind_groups;
	u32 land_first = 0;
	{
		TF_ZONE("Far view: batched");
		m_batch->begin();
		const auto added = [&](const std::vector<Placed> &tiles, std::vector<FarRecord> &records) {
			std::vector<u32> slots;
			slots.reserve(tiles.size());
			records.reserve(tiles.size());
			for (const Placed &p : tiles) {
				records.push_back(record(p));
				slots.push_back(m_batch->add(p.world, records.back(), p.local));
			}
			return slots;
		};
		std::vector<FarRecord> drawn_records, behind_records;
		const std::vector<u32> drawn_slots = added(drawn, drawn_records), behind_slots = added(behind, behind_records);
		under_groups = groups(drawn, drawn_slots, drawn_records, Pass::Under);
		land_first = m_batch->mark(); // (from here, in the land's depth: what the cull tests)
		land_groups = groups(drawn, drawn_slots, drawn_records, Pass::Land);
		behind_groups = groups(behind, behind_slots, behind_records, Pass::Behind);
		trace::count("Far view: faces, tops [#]", kinds[0], trace::Fold::Sum);
		trace::count("Far view: faces, walls [#]", kinds[1], trace::Fold::Sum);
		trace::count("Far view: faces, skirts [#]", kinds[2], trace::Fold::Sum);
		m_batch->upload();
		trace::count("Far view: batched commands [#]", (double)m_batch->commands(), trace::Fold::Sum);
		trace::count("Far view: shapes MB backed", (double)m_shapes->bytes() / (1 << 20), trace::Fold::Max);
		trace::count("Far view: shapes MB used", (double)m_shapes->used() / (1 << 20), trace::Fold::Max);
		trace::count("Far view: arena MB", (double)driver->farHeld().bytes / (1 << 20), trace::Fold::Max);
		trace::count("Far view: arena MB used", (double)driver->farHeld().used / (1 << 20), trace::Fold::Max);
	}
	const v3f eye = camera.getAbsolutePosition();
	if (m_culling) {
		TF_ZONE("Far view: cull");
		gpu::Zone gpu("Far view: cull");
		const Batch::Frame f = m_batch->frame();
		m_cull->hide({ .instances = f.instances, .boxes = f.boxes, .commands = f.commands, .first = land_first,
			.count = (u32)m_batch->commands() - land_first, .eye = eye });
		trace::count("Far view: cull tested [#]", (double)m_cull->tested(), trace::Fold::Sum);
		trace::count("Far view: cull hidden [#]", (double)m_cull->hidden(), trace::Fold::Sum);
	}
	// drawn after the near world (round): what its depth hides of each tile, this frame, to the pixel (after the
	// cull: what that hid isn't asked)
	if (m_deferred) {
		TF_ZONE("Far view: seen");
		gpu::Zone gpu("Far view: seen", gpu::Count::Pipeline);
		const Batch::Frame f = m_batch->frame();
		// (only where its passes draw: round the near world's solids)
		driver->stencilOnlyUnmarked(true);
		m_seen->hide({ .instances = f.instances, .commands = f.commands, .boxes = f.command_boxes,
			.count = (u32)m_batch->commands(),
			.view_projection = driver->getTransform(video::ETS_PROJECTION) * driver->getTransform(video::ETS_VIEW) });
		trace::count("Far view: seen asked [#]", (double)m_batch->commands(), trace::Fold::Sum);
	}

	// a pass's groups drawn: each region under its mask (none under the near world: it's drawn whole there)
	// (how: as it is, each shader its own; its depth alone, every tile by FAR_DEPTH; or shaded where that depth's nearest,
	// every tile by FAR_EARLY, its depth tested equal and left)
	enum class How { Whole, Depth, Shade };
	const auto draw = [&](const std::vector<Group> &passed, Pass pass, How how) {
		for (const Group &g : passed) {
			const Mask::Face *f = pass == Pass::Under ? nullptr : m_mask->face(g.face);
			m_state->mask = f ? 1 : 0;
			if (f) {
				m_state->mask_size[0] = (float)f->width;
				m_state->mask_size[1] = (float)f->height;
				m_state->mask_base = f->base;
			}
			m_material.setTexture(0, f ? f->texture : nullptr);
			m_material.setTexture(1, f ? f->plants : nullptr);
			const video::E_MATERIAL_TYPE type = m_material.MaterialType;
			for (int early = 0; early < 2; early++) {
				const Group::Calls &c = g.calls[early];
				if (how == How::Depth)
					m_material.MaterialType = m_depth_type;
				else if (early || how == How::Shade)
					m_material.MaterialType = m_early_type;
				m_material.ColorMask = how == How::Depth ? video::ECP_NONE : video::ECP_ALL;
				m_material.ZWriteEnable = how == How::Shade ? video::EZW_OFF : video::EZW_ON;
				m_material.ZBuffer = how == How::Shade ? video::ECFN_EQUAL : video::ECFN_LESSEQUAL;
				// its land drawn both sides (its walls facing away are dropped by the shader: boxVertex)
				m_material.BackfaceCulling = m_material.FrontfaceCulling = false;
				// (each call counted by what it is: where the work that shows nothing is, gputime's Count::Pipeline)
				const auto counted = [&](int kind) { return std::string_view(COUNTED[(int)pass][kind][early]); };
				if (c.boxes.count) {
					m_state->boxes = 1;
					driver->setMaterial(m_material);
					gpu::Zone zone(counted(0), gpu::Count::Pipeline);
					m_batch->draw(c.boxes);
					m_state->boxes = 0;
				}
				// its plants' faces turned from the eye culled: the back, or a mirrored grid's front
				for (int side = 0; side < 2; side++) {
					if (!c.crowns[side].count)
						continue;
					m_material.BackfaceCulling = side == 0;
					m_material.FrontfaceCulling = side == 1;
					driver->setMaterial(m_material);
					gpu::Zone zone(counted(1), gpu::Count::Pipeline);
					m_batch->draw(c.crowns[side]);
				}
				m_material.MaterialType = type;
			}
		}
		m_material.BackfaceCulling = m_material.FrontfaceCulling = false;
		m_material.ColorMask = video::ECP_ALL;
		m_material.ZWriteEnable = video::EZW_ON;
		m_material.ZBuffer = video::ECFN_LESSEQUAL;
	};
	// a pass's groups (and those after it, in the same depth), its depth first where that's on: then each pixel's shaded
	// once, by what shows there, not each layer of land and crowns behind it too (far_view_count_pixels counted 3–6
	// times the screen, 2026-12-23). Not with the mask shown: the shading pass has no discards, so none to paint.
	const bool depth_first = m_depth_first && !m_debug_mask;
	const auto drawAll = [&](std::initializer_list<std::pair<const std::vector<Group> *, Pass>> passes) {
		const auto each = [&](How how) {
			for (const auto &[groups, pass] : passes) {
				m_state->behind = pass == Pass::Behind ? 1 : 0;
				draw(*groups, pass, how);
			}
			m_state->behind = 0;
		};
		if (!depth_first)
			return each(How::Whole);
		{
			gpu::Zone gpu(m_state->under > 0 ? "Far view: under, depth" : "Far view: land, depth");
			each(How::Depth);
		}
		gpu::Zone gpu(m_state->under > 0 ? "Far view: under, shaded" : "Far view: land, shaded");
		each(How::Shade);
	};

	// First, in the camera's depth, the land under the near world, which shows only through the cracks between its
	// blocks' meshes; its depth dropped after. Then the land, in its own depth (against the camera's near plane, a
	// tenth of a block, kilometres off a tile's walls behind its ground came through), and in the same pass what fills
	// its gaps: each tile's skirts and the stand-ins, kept behind all land by the shader (the depth's back slice:
	// far_globe_shader). The near world draws over it all, and only where it has land.
	const core::matrix4 projection = driver->getTransform(video::ETS_PROJECTION);
	core::matrix4 own;
	own.buildProjectionMatrixPerspectiveFovLH(camera.getFOV(), camera.getAspectRatio(),
			std::max(m_open * edge::nearShare(&camera) * BS, 0.1f * BS), std::max(camera.getFarValue(), m_reach));
	// (each tile placed by its instance: far_globe_shader)
	driver->setTransform(video::ETS_WORLD, core::IdentityMatrix);
	// Drawn round the near world's solids (m_deferred: they're drawn and marked): only where they aren't, and its
	// depth there put back after each part, never cleared (the near world's is what its water's drawn against)
	const bool round = m_deferred;
	const auto clearDepth = [&] {
		if (round)
			driver->depthResetUnmarked();
		else
			driver->clearBuffers(video::ECBF_DEPTH);
	};
	// (a frame in some, what it shades counted: far_view_count_pixels)
	const core::dimension2du screen = driver->getCurrentRenderTargetSize();
	m_state->counting = m_pixels_shaded && m_pixels_shaded->begin(screen.Width * screen.Height) ? 1.f : 0.f;
	const auto drawUnder = [&] {
		TF_ZONE("Far view: under");
		gpu::Zone gpu("Far view: under");
		m_state->under = 1;
		drawAll({ { &under_groups, Pass::Under } });
		m_state->under = 0;
	};
	const auto drawLand = [&] {
		driver->setTransform(video::ETS_PROJECTION, own);
		{
			TF_ZONE("Far view: land");
			gpu::Zone gpu("Far view: land");
			// (the land first: the stand-ins behind are mostly hidden by it, early)
			drawAll({ { &land_groups, Pass::Land }, { &behind_groups, Pass::Behind } });
		}
		if (m_culling) {
			TF_ZONE("Far view: cull, land kept");
			gpu::Zone gpu("Far view: cull, land kept");
			m_cull->keep(Cull::Depth::Land, own * driver->getTransform(video::ETS_VIEW), eye);
		}
		driver->setTransform(video::ETS_PROJECTION, projection);
	};
	if (round) {
		// round the near world: the land first, marked as it's drawn, then what's under the near world only where
		// neither drew, its cracks (drawn first, the land drew over all but them: 2 M pixels a frame in the open, 2026-12-23)
		driver->stencilOnlyUnmarkedMarking(true);
		drawLand();
		driver->stencilOnlyUnmarkedMarking(false);
		// (no depth put back first: where neither drew, it's still the frame's clear, a screen's pass saved)
		driver->stencilOnlyUnmarked(true);
		drawUnder();
		driver->stencilOnlyUnmarked(false);
	} else {
		drawUnder();
		clearDepth();
		drawLand();
	}
	m_state->mask = 0;
	if (m_state->counting > 0) {
		m_pixels_shaded->end();
		m_state->counting = 0;
	}
	clearDepth();
}

} // namespace far
