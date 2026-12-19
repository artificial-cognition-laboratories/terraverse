// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/client/views/game/far/tiles/coverage.h"
#include "src/engine/platform/util/math/numeric.h"
#include <chrono>
#include <functional>
#include <set>
#include <unordered_map>
#include <vector>

class AtlasView;
class MapBlock;
class MapSector;

/*
	The map's draw list made again (the loops culler: every loaded column
	visited), a share a frame: a planet's ~4 000 blocks in range were 10–20 ms
	in one go, a frame dropped each time. The list drawn meanwhile is the last
	one; this one's taken whole when it's done. Each column is looked up again
	when it's visited (one gone since it began is passed by), and each block it
	keeps is held (refGrab) till it's taken or this goes.
*/
class DrawListBuild
{
public:
	struct Opts
	{
		const std::unordered_map<v2s16, MapSector *> &sectors;
		AtlasView *atlas;   // each block where the eye sees it (none: off a planet)
		bool range_all;     // every block, however far (the range's off)
		f32 wanted_range;   // nodes
		v3f camera;         // BS, absolute
		v3s16 camera_offset;
		v3s16 box_min, box_max; // the blocks in range, off a planet
		MeshGrid grid;
		std::function<bool(MapBlock *)> occluded; // none: no occlusion culling
		std::function<MapBlock *(v3s16)> block;   // the map's, if it's loaded (a grid's mesh block)
	};
	explicit DrawListBuild(Opts o);
	~DrawListBuild();
	DrawListBuild(const DrawListBuild &) = delete;
	DrawListBuild &operator=(const DrawListBuild &) = delete;

	// Columns visited till `until` (always one): whether it's done. `culled`: the camera's frustum, now.
	using Culled = std::function<bool(v3f, f32)>;
	bool step(std::chrono::steady_clock::time_point until, const Culled &culled);

	// What it made, the blocks held handed over (each held once): drawn far to near from `camera_block`
	struct Made
	{
		std::vector<std::pair<v3s16, MapBlock *>> drawlist;
		std::vector<MapBlock *> keeplist;
		far::Coverage coverage;
		u32 loaded = 0, in_range = 0, frustum_culled = 0, occlusion_culled = 0;
	};
	Made take(v3s16 camera_block);

private:
	void visit(const MapSector &sector, const Culled &culled);
	void keep(MapBlock *block);
	void draw(MapBlock *block);

	Opts o;
	std::vector<v2s16> m_columns;
	size_t m_next = 0;
	std::set<v3s16> m_shortlist; // (a grid of several blocks a mesh: its mesh blocks, added once at the end)
	Made m_made;
};
