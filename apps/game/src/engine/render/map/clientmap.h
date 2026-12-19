// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#pragma once

#include "src/engine/render/map/shaped_boxes.h"
#include "src/engine/render/map/march/pass.h"
#include "src/engine/render/map/march/pool.h"
#include "src/engine/render/map/near_draws.h"
#include "src/engine/render/map/gpu_blocks.h"
#include "src/engine/render/map/draw_list_build.h"
#include <memory>

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/client/views/game/far/tiles/coverage.h"
#include "src/engine/render/map/near_meshes.h"
#include <ISceneNode.h>
#include <map>
#include <functional>

struct MapDrawControl
{
	// Wanted drawing range
	float wanted_range = 0.0f;
	// Overrides limits by drawing everything
	bool range_all = false;
	// Allow rendering out of bounds
	bool allow_noclip = false;
	// show a wire frame for debugging
	bool show_wireframe = false;
};

class Client;
class RenderingEngine;

enum CameraMode : int;

namespace scene
{
	class IMeshBuffer;
}

namespace video
{
	class IVideoDriver;
}

struct CachedMeshBuffer {
	std::vector<scene::IMeshBuffer*> buf;
	u8 age = 0;

	void drop();
};

using CachedMeshBuffers = std::unordered_map<std::string, CachedMeshBuffer>;

using ModifyMaterialCallback = std::function<void(video::SMaterial& /* material */, bool /* is_foliage */)>;

/*
	ClientMap

	This is the only map class that is able to render itself on screen.
*/

class AtlasView; // Terraverse

class ClientMap : public Map, public scene::ISceneNode
{
public:
	// Terraverse: as the map's, kept while it's unchanged (ShapedBoxes)
	bool getShapedBoxes(v3s16 p, std::vector<aabb3f> &out) override;

	ClientMap(
			Client *client,
			RenderingEngine *rendering_engine,
			MapDrawControl &control,
			s32 id
	);

	bool maySaveBlocks() override
	{
		return false;
	}

	void updateCamera(v3f pos, v3f dir, f32 fov, v3s16 offset, video::SColor light_color);

	/*
		Forcefully get a sector from somewhere
	*/
	MapSector * emergeSector(v2s16 p) override;

	/*
		ISceneNode methods
	*/

	virtual void OnRegisterSceneNode() override;

	virtual void render() override;

	virtual const aabb3f &getBoundingBox() const override
	{
		return m_box;
	}

	void getBlocksInViewRange(v3s16 cam_pos_nodes,
		v3s16 *p_blocks_min, v3s16 *p_blocks_max, float range=-1.0f);

	// The draw list made again: on a planet a share a frame (call it each frame while buildingDrawList())
	void updateDrawList();
	bool buildingDrawList() const { return (bool)m_building; }
	/// @brief clears m_drawlist and m_keeplist
	void clearDrawList();

	// Terraverse: an atlas planet's view from the camera, up to date (null
	// on any other world): how its blocks, and the far view's tiles, are drawn
	AtlasView *atlasView();
	// Terraverse: the blocks the near world draws, by column (made with the draw list)
	const far::Coverage &coverage() const { return m_coverage; }

	/// @brief Calculate statistics about the map and keep the blocks alive
	void touchMapBlocks();

	/// @brief returns a distance-sorted list of all block mesh positions
	// The blocks it holds, nearest the camera first: only those with meshes, or every one with nodes (Terraverse,
	// sprint 181: a block's plants found as it comes, not once it's meshed)
	enum class Held { Meshed, Loaded };
	void getBlocksWithMeshes(std::vector<v3s16> &out, Held which = Held::Meshed);

	void updateDrawListShadow(v3f shadow_light_pos, v3f shadow_light_dir, float radius, float length);
	void clearDrawListShadow();

	// Returns true if draw list needs updating before drawing the next frame.
	bool needsUpdateDrawList() { return m_needs_update_drawlist; }
	// Terraverse: a block's mesh came or went since the draw list was made:
	// it's made again soon (Game, at most a few times a second while flying)
	void meshesChanged() { m_meshes_changed = true; }
	bool haveMeshesChanged() const { return m_meshes_changed; }

	void renderMap(video::IVideoDriver* driver, s32 pass);

	void renderMapShadows(video::IVideoDriver *driver,
			ModifyMaterialCallback cb, s32 pass, int frame, int total_frames);

	int getBackgroundBrightness(float max_d, u32 daylight_factor,
			int oldvalue, bool *sunlight_seen_result);

	void renderPostFx(CameraMode cam_mode);

	void invalidateMapBlockMesh(MapBlockMesh *mesh);

	// For debug printing
	void PrintInfo(std::ostream &out) override;

	const MapDrawControl & getControl() const { return m_control; }
	// Terraverse: where a block's ground textures come from and go back to (march::Pool)
	const std::shared_ptr<march::Pool> &groundTextures() const { return m_ground_textures; }
	f32 getWantedRange() const { return m_control.wanted_range; }
	f32 getCameraFov() const { return m_camera_fov; }

	void onSettingChanged(std::string_view name, bool all);

protected:
	// use drop() instead
	virtual ~ClientMap();

	void reportMetrics(u64 save_time_us, u32 saved_blocks, u32 all_blocks) override;
private:
	bool isMeshOccluded(MapBlock *mesh_block, u16 mesh_size, v3s16 cam_pos_nodes);

	bool useLoopsCuller() const;

	// update the vertex order in transparent mesh buffers
	void updateTransparentMeshBuffers();

	// Orders blocks by distance to the camera
	class MapBlockComparer
	{
	public:
		MapBlockComparer(const v3s16 &camera_block) : m_camera_block(camera_block) {}

		bool operator() (const v3s16 &left, const v3s16 &right) const
		{
			auto distance_left = left.getDistanceFromSQ(m_camera_block);
			auto distance_right = right.getDistanceFromSQ(m_camera_block);
			return distance_left > distance_right || (distance_left == distance_right && left > right);
		}

	private:
		v3s16 m_camera_block;
	};

	Client *m_client;
	RenderingEngine *m_rendering_engine;

	aabb3f m_box = aabb3f(-BS * 1000000, -BS * 1000000, -BS * 1000000,
		BS * 1000000, BS * 1000000, BS * 1000000);

	MapDrawControl &m_control;

	v3f m_camera_position = v3f(0,0,0);
	v3f m_camera_direction = v3f(0,0,1);
	f32 m_camera_fov = M_PI;
	v3s16 m_camera_offset;
	// Terraverse: an atlas planet's blocks as the eye sees them (null on any
	// other world); atlasView() keeps it up to the camera
	std::unique_ptr<AtlasView> m_atlas_view;
	far::Coverage m_coverage;
	NearMeshes m_near; // Terraverse: the blocks' meshes kept on the card, their RAM let go of
	// Terraverse: the opaque block buffers in the driver's near arena, drawn a call a material (made when first drawn)
	std::unique_ptr<NearDraws> m_batched;
	NearDraws &batched();
	// Terraverse: the blocks the GPU culls and draws wholly (sprint 137), made when first drawn (none: the CPU's)
	std::unique_ptr<GpuBlocks> m_gpu_blocks;
	bool m_gpu_blocks_tried = false;
	u64 m_drawlist_made = 0; // changes each time m_drawlist is made anew
	// Terraverse: the ground's textures kept for the next block (sprint 164: deleting one stalled the driver); shared
	// with each block's, which can outlive the map
	std::shared_ptr<march::Pool> m_ground_textures;
	std::unique_ptr<march::Pass> m_ground; // Terraverse: natural ground drawn from its heights (sprint 135), made when first drawn
	ShapedBoxes m_shaped_boxes; // Terraverse: what's stood on, kept while the map's unchanged
	video::SColor m_camera_light_color = video::SColor(0xFFFFFFFF);
	bool m_needs_update_transparent_meshes = true;

	// Terraverse: far to near (MapBlockComparer), sorted once when it's made (a map's inserts and frees were a share of
	// updateDrawList)
	std::vector<std::pair<v3s16, MapBlock*>> m_drawlist;
	// List of additional blocks to keep (relevant with mesh_chunk > 1, since
	// not all blocks contain a mesh)
	std::vector<MapBlock*> m_keeplist;
	std::unique_ptr<DrawListBuild> m_building; // Terraverse: the next draw list, being made
	void updateDrawListWalked();
	std::map<v3s16, MapBlock*> m_drawlist_shadow;
	bool m_needs_update_drawlist;
	bool m_meshes_changed = false; // Terraverse: meshesChanged()
	CachedMeshBuffers m_dynamic_buffers;

	bool m_cache_trilinear_filter;
	bool m_cache_bilinear_filter;
	bool m_cache_anistropic_filter;
	bool m_cache_transparency_sorting_group_by_buffers;
	u16 m_cache_transparency_sorting_distance;

	bool m_loops_occlusion_culler;
	bool m_enable_raytraced_culling;
};
