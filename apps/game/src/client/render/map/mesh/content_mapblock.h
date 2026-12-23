// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#pragma once

#include "src/client/views/game/sward/herb.h"

#include <optional>
#include <unordered_map>

#include "src/engine/build/define/content/nodedef.h"
#include "src/client/render/map/mesh/corner_lights.h"
#include "src/client/render/textures/tile.h"
#include "library/universe/worlds/gen/terra/planet/src/atlas.h" // Terraverse: cut cells
#include "library/universe/form/shape/shape.h" // Terraverse: cut nodes
#include <functional>

struct MeshMakeData;
#include "src/engine/runtime/sim/ground/ground.h" // ground::Top: its tops are cached by value
struct MeshCollector;

struct LightPair {
	u8 lightDay;
	u8 lightNight;

	LightPair() = default;
	explicit LightPair(u16 value) : lightDay(value & 0xff), lightNight(value >> 8) {}
	LightPair(u8 valueA, u8 valueB) : lightDay(valueA), lightNight(valueB) {}
	LightPair(float valueA, float valueB) :
		lightDay(core::clamp(core::round32(valueA), 0, 255)),
		lightNight(core::clamp(core::round32(valueB), 0, 255)) {}
	operator u16() const { return lightDay | lightNight << 8; }
};

struct LightInfo {
	float light_day;
	float light_night;
	float light_boosted;

	LightPair getPair(float sunlight_boost = 0.0f) const
	{
		return LightPair(
			(1 - sunlight_boost) * light_day
			+ sunlight_boost * light_boosted,
			light_night);
	}
};

struct LightFrame {
	f32 lightsDay[8];
	f32 lightsNight[8];
	bool sunlight[8];
};

class MapblockMeshGenerator
{
public:
	MapblockMeshGenerator(MeshMakeData *input, MeshCollector *output);
	void generate();

	// Terraverse: for the block's ground drawn from its heights (march::Builder, sprint 135): a node's smoothed
	// ground (absolute; none if it isn't), the light over it (`below`: blocks under its column's top), and the nodes
	// whose tops it holds (MAP_BLOCKSIZE³, x fastest), left out here
	const ground::Top *groundTopAt(v3s16 p) const { return groundTop(p); }
	video::SColor groundLight(v3s16 p, int below) const;
	void leave(const std::vector<bool> *taken) { m_taken = taken; }
	// Whether what it drew depends on the block's detail (ground or a cut node drawn here): if not, the block needn't
	// be made again when its detail changes (its ground's heights hold every level)
	bool usedDetail() const { return m_used_detail; }
	// Terraverse (2026-12-23): its small plants (plant blocks in their cells, plots' crops) handed to `to`, not drawn:
	// the grass draws them, instanced (sward::Herb)
	void handHerbs(std::vector<sward::Herb> *to) { m_herbs = to; }

private:
	MeshMakeData *const data;
	MeshCollector *const collector;
	size_t collectedVertices() const; // Terraverse
	static const char *drawtypeName(NodeDrawType t);

	const NodeDefManager *const nodedef;

	const v3s16 blockpos_nodes;

// current node
	struct {
		v3s16 p; // relative to blockpos_nodes
		v3f origin; // p in BS space
		MapNode n;
		const ContentFeatures *f;
		LightFrame lframe; // smooth lighting
		video::SColor lcolor; // unsmooth lighting
	} cur_node;

	// Terraverse: the quarter grid's plants standing in the block (sprint 171: spots::of lays them)
	void drawSpots();

// lighting
	// (lift: from that many nodes up, a slice of natural ground: lit as its column's top)
	void getSmoothLightFrame(s16 lift = 0);
	LightInfo blendLight(const v3f &vertex_pos);
	video::SColor blendLightColor(const v3f &vertex_pos);
	video::SColor blendLightColor(const v3f &vertex_pos, const v3f &vertex_normal);
	CornerLights m_corner_lights; // Terraverse: a node's ground's, each blended once (sprint 134)

	void useTile(TileSpec *tile_ret, int index = 0, u8 set_flags = 0,
		u8 reset_flags = 0, bool special = false);
	void getTile(int index, TileSpec *tile_ret);
	void getTile(v3s16 direction, TileSpec *tile_ret);
	void getSpecialTile(int index, TileSpec *tile_ret, bool apply_crack = false);

// face drawing
	void drawQuad(const TileSpec &tile, v3f *vertices, const v3s16 &normal = v3s16(0, 0, 0),
		float vertical_tiling = 1.0);

// cuboid drawing!
	template <typename Fn>
	void drawCuboid(const aabb3f &box, const TileSpec *tiles, int tilecount,
			const f32 *txc, u8 mask, Fn &&face_lighter);
	static void generateCuboidTextureCoords(aabb3f const &box, f32 *coords);
	void drawAutoLightedCuboid(aabb3f box, const TileSpec &tile, f32 const *txc	= nullptr, u8 mask = 0);
	void drawAutoLightedCuboid(aabb3f box, const TileSpec *tiles, int tile_count, f32 const *txc = nullptr, u8 mask = 0);
	u8 getNodeBoxMask(aabb3f box, u8 solid_neighbors, u8 sametype_neighbors) const;

// liquid-specific
	struct LiquidData {
		struct NeighborData {
			f32 level;
			content_t content;
			bool is_same_liquid;
			bool top_is_same_liquid;
		};

		bool top_is_same_liquid;
		bool draw_bottom;
		TileSpec tile;
		TileSpec tile_top;
		content_t c_flowing;
		content_t c_source;
		video::SColor color_top;
		NeighborData neighbors[3][3];
		f32 corner_levels[2][2];
	};
	LiquidData cur_liquid;

	void prepareLiquidNodeDrawing();
	void getLiquidNeighborhood();
	void calculateCornerLevels();
	f32 getCornerLevel(int i, int k) const;
	void drawLiquidSides();
	void drawLiquidTop();
	void drawLiquidBottom();

// raillike-specific
	// name of the group that enables connecting to raillike nodes of different kind
	static const std::string raillike_groupname;
	struct RaillikeData {
		int raillike_group;
	};
	RaillikeData cur_rail;
	bool isSameRail(v3s16 dir);

// plantlike-specific
	struct PlantlikeData {
		PlantlikeStyle draw_style;
		v3f offset;
		float scale;
		float rotate_degree;
		bool random_offset_Y;
		int face_num;
		float plant_height;
	};
	PlantlikeData cur_plant;

	void drawPlantlikeQuad(const TileSpec &tile, float rotation, float quad_offset = 0,
		bool offset_top_only = false);
	void drawPlantlike(const TileSpec &tile, bool is_rooted = false);

// firelike-specific
	void drawFirelikeQuad(const TileSpec &tile, float rotation, float opening_angle,
		float offset_h, float offset_v = 0.0);

// drawtypes

	template <bool LIQUID>
	void drawSolidNode();
	void drawCutFace(); // Terraverse
	// Terraverse: natural loose ground's shape (ground::Ground)
	// Its top, if it's smoothed ground; held by the generator (never copied: a top's ~600 bytes, asked for many times
	// a node)
	const ground::Top *groundTop(v3s16 p) const;
	const std::vector<bool> *m_taken = nullptr; // Terraverse: nodes whose ground's drawn from heights (leave)
	bool m_used_detail = false; // Terraverse: (usedDetail)
	std::vector<sward::Herb> *m_herbs = nullptr; // Terraverse: (handHerbs)
	std::optional<ground::Top> findGroundTop(v3s16 p) const; // groundTop, worked out
	// Each node's top, once a mesh: a node's asked of by itself and its six neighbours, and each
	// asking walks its column (a buried block: 28 000 walks, 100–200 ms)
	mutable std::unordered_map<v3s16, std::optional<ground::Top>> m_tops;
	mutable std::vector<const std::optional<ground::Top> *> m_top_at; // m_tops' by the area's index, once asked
	// ... and each column's surface, once: every block under it reads it for its slice
	mutable std::unordered_map<v3s16, std::optional<ground::Top>> m_surfaces;
	mutable std::unordered_map<u64, ground::Column> m_columns; // Terraverse: each column's surface searched once (ground::Ground::top)
	void drawGround(const ground::Top &top);
	// how low each wall at its sides goes, by voxel along the side (sixteenths)
	std::array<std::array<int, shape::STEPS>, 4> wallBottoms(const ground::Top &top, const bool (&open)[4]) const;
	// Terraverse: a cut node's sixteenths (MeshMakeData::m_shapes)
	const shape::Shape *cutShape(v3s16 p) const;
	// ... by each node of the area, found once: asked of several times a node, the map's lookups were 8% of the
	// game's time (sprint 131's profile); past the area, looked up as before
	std::vector<const shape::Shape *> m_shape_at;
	void drawShape(const shape::Shape &s);
	// Terraverse: a quad of sixteenths facing `face` (tile_dirs), wound to
	// face it; lit smoothly, or with `flat`
	void voxelQuad(const TileSpec &tile, int face, std::array<v3f, 4> q,
			const std::function<v2f(const v3f &)> &uv, video::SColor flat);
	static std::vector<v3f> cutFace(const planet::Atlas::Cut &cut, size_t plane);

	void drawLiquidNode();
	void drawGlasslikeNode();
	void drawGlasslikeFramedNode();
	void drawAllfacesNode();
	void drawTorchlikeNode();
	void drawSignlikeNode();
	void drawPlantlikeNode();
	void drawPlantlikeRootedNode();
	void drawFirelikeNode();
	void drawFencelikeNode();
	void drawRaillikeNode();
	void drawNodeboxNode();
	void drawMeshNode();

// common
	void errorUnknownDrawtype();
	void drawNode();
};
