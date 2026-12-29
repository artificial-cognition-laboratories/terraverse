// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#include "library/platform/trace/trace.h"
#include "src/engine/build/define/content/sunk.h"
#include <chrono>
#include <cmath>
#include "src/client/render/map/mesh/content_mapblock.h"
#include "src/engine/runtime/state/map/plant_cell.h"
#include "src/client/render/map/mesh/coarsen.h"
#include "src/client/render/map/mesh/spots.h" // Terraverse

#include "library/universe/worlds/gen/terra/planet/src/atlas.h" // Terraverse
#include "src/engine/runtime/sim/ground/ground.h" // Terraverse
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/util/data/basic_macros.h"
#include "src/engine/platform/util/math/numeric.h"
#include "src/engine/platform/util/math/directiontables.h"
#include "src/engine/platform/util/timing/tracy_wrapper.h"
#include "src/client/render/map/mesh/mapblock_mesh.h"
#include "src/client/render/map/mesh/node_visuals.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/client/render/textures/tile.h"
#include "src/client/render/mesh/mesh.h"
#include "src/client/render/map/mesh/collector.h"
#include "src/engine/platform/system/profiler.h"
#include <map>
#include "src/client/render/renderingengine.h"
#include "src/client/world/session/client.h"
#include "src/engine/platform/base/noise.h"
#include <SMesh.h>
#include <IMeshBuffer.h>

// Distance of light extrapolation (for oversized nodes)
// After this distance, it gives up and considers light level constant
#define SMOOTH_LIGHTING_OVERSIZE 1.0

// Node edge count (for glasslike-framed)
#define FRAMED_EDGE_COUNT 12

// Node neighbor count, including edge-connected, but not vertex-connected
// (for glasslike-framed)
// Corresponding offsets are listed in g_27dirs
#define FRAMED_NEIGHBOR_COUNT 18

// Maps light index to corner direction
static constexpr v3s16 light_dirs[8] = {
	v3s16(-1, -1, -1),
	v3s16(-1, -1,  1),
	v3s16(-1,  1, -1),
	v3s16(-1,  1,  1),
	v3s16( 1, -1, -1),
	v3s16( 1, -1,  1),
	v3s16( 1,  1, -1),
	v3s16( 1,  1,  1),
};

// Direction of solid node tiles
static constexpr v3s16 tile_dirs[6] = {
	v3s16( 0,  1,  0),
	v3s16( 0, -1,  0),
	v3s16( 1,  0,  0),
	v3s16(-1,  0,  0),
	v3s16( 0,  0,  1),
	v3s16( 0,  0, -1)
};

// we have this order for some reason...
static constexpr v3s16 nodebox_connection_dirs[6] = {
	v3s16( 0,  1,  0), // top
	v3s16( 0, -1,  0), // bottom
	v3s16( 0,  0, -1), // front
	v3s16(-1,  0,  0), // left
	v3s16( 0,  0,  1), // back
	v3s16( 1,  0,  0), // right
};

// Maps cuboid face and vertex indices to the corresponding light index
static constexpr u8 light_indices[6][4] = {
	{3, 7, 6, 2},
	{0, 4, 5, 1},
	{6, 7, 5, 4},
	{3, 2, 0, 1},
	{7, 3, 1, 5},
	{2, 6, 4, 0},
};

// Standard index set to make a quad on 4 vertices
static constexpr u16 quad_indices_02[] = {0, 1, 2, 2, 3, 0};
static constexpr u16 quad_indices_13[] = {0, 1, 3, 3, 1, 2};
static const auto &quad_indices = quad_indices_02;

const std::string MapblockMeshGenerator::raillike_groupname = "connect_to_raillike";

MapblockMeshGenerator::MapblockMeshGenerator(MeshMakeData *input, MeshCollector *output):
	data(input),
	collector(output),
	nodedef(data->m_nodedef),
	blockpos_nodes(data->m_blockpos * MAP_BLOCKSIZE)
{
	if (!data->m_shapes.empty()) {
		const VoxelArea &area = data->m_vmanip.m_area;
		m_shape_at.assign((size_t)area.getVolume(), nullptr);
		for (const auto &[p, shape] : data->m_shapes)
			if (area.contains(p))
				m_shape_at[(size_t)area.index(p)] = &shape;
	}
}

void MapblockMeshGenerator::useTile(TileSpec *tile_ret, int index, u8 set_flags,
		u8 reset_flags, bool special)
{
	if (special)
		getSpecialTile(index, tile_ret, cur_node.p == data->m_crack_pos_relative);
	else
		getTile(index, tile_ret);

	for (auto &layer : tile_ret->layers) {
		layer.material_flags |= set_flags;
		layer.material_flags &= ~reset_flags;
	}
}

// Returns a tile, ready for use, non-rotated.
void MapblockMeshGenerator::getTile(int index, TileSpec *tile_ret)
{
	getNodeTileN(cur_node.n, cur_node.p, index, data, *tile_ret);
}

// Returns a tile, ready for use, rotated according to the node facedir.
void MapblockMeshGenerator::getTile(v3s16 direction, TileSpec *tile_ret)
{
	getNodeTile(cur_node.n, cur_node.p, direction, data, *tile_ret);
}

// Returns a special tile, ready for use, non-rotated.
void MapblockMeshGenerator::getSpecialTile(int index, TileSpec *tile_ret, bool apply_crack)
{
	const ContentFeatures &f = *cur_node.f;
	*tile_ret = f.visuals->special_tiles[index];
	TileLayer *top_layer = nullptr;

	for (auto &layernum : tile_ret->layers) {
		TileLayer *layer = &layernum;
		if (layer->empty())
			continue;
		top_layer = layer;
		if (!layer->has_color)
			layer->color = f.visuals->getColor(f, cur_node.n.param2);
	}

	if (apply_crack)
		top_layer->material_flags |= MATERIAL_FLAG_CRACK;
}

void MapblockMeshGenerator::drawQuad(const TileSpec &tile, v3f *coords, const v3s16 &normal,
	float vertical_tiling)
{
	const v2f tcoords[4] = {v2f(0.0, 0.0), v2f(1.0, 0.0),
		v2f(1.0, vertical_tiling), v2f(0.0, vertical_tiling)};
	video::S3DVertex vertices[4];
	v3f normal2 = v3f::from(normal);
	for (int j = 0; j < 4; j++) {
		vertices[j].Pos = coords[j] + cur_node.origin;
		vertices[j].Normal = normal2;
		if (data->m_smooth_lighting)
			vertices[j].Color = blendLightColor(coords[j]);
		else
			vertices[j].Color = cur_node.lcolor;
		vertices[j].TCoords = tcoords[j];
	}
	collector->append(tile, vertices, 4, quad_indices, 6);
}

// A face's texture coordinates within its node (0 to 1), placed in a texture spanning `scale` nodes from the
// node's place (Terraverse: shared by cubes and the smoothed and cut ground, so a material's pixels are the
// same size on both)
static v2f worldAlignedUV(int face, v2f tcoords, v3s16 alignment, int scale)
{
	if (scale <= 1)
		return tcoords;
	// Maps uv dimension of every face to world dimension xyz
	constexpr int coord_dim[12] = {
		0, 2, // up
		0, 2, // down
		2, 1, // right
		2, 1, // left
		0, 1, // back
		0, 1, // front
	};
	const auto wrap = [scale](s16 v) { return (float)(((v % scale) + scale) % scale); };
	float x = wrap(alignment[coord_dim[face * 2]]);
	float y = wrap(alignment[coord_dim[face * 2 + 1]]);
	// Faces grow in different directions
	y = face != 1 ? tcoords.Y + ((scale - 1) - y) : tcoords.Y + y;
	x = face == 3 || face == 4 ? tcoords.X + ((scale - 1) - x) : tcoords.X + x;
	return v2f(x / scale, y / scale);
}

static std::array<video::S3DVertex, 24> setupCuboidVertices(const aabb3f &box,
		const f32 *txc, const TileSpec *tiles, int tilecount, v3s16 alignment)
{
	v3f min = box.MinEdge;
	v3f max = box.MaxEdge;

	// Texture coords are [0,1] if not specified otherwise
	f32 uniform_txc[24];
	if (!txc) {
		for (int i = 0; i != 24; ++i) {
			uniform_txc[i] = (i % 4 < 2) ? 0.0f : 1.0f;
		}
		txc = uniform_txc;
	}

	std::array<video::S3DVertex, 24> vertices = {{
		// top
		video::S3DVertex(min.X, max.Y, max.Z, 0, 1, 0, {}, txc[0], txc[1]),
		video::S3DVertex(max.X, max.Y, max.Z, 0, 1, 0, {}, txc[2], txc[1]),
		video::S3DVertex(max.X, max.Y, min.Z, 0, 1, 0, {}, txc[2], txc[3]),
		video::S3DVertex(min.X, max.Y, min.Z, 0, 1, 0, {}, txc[0], txc[3]),
		// bottom
		video::S3DVertex(min.X, min.Y, min.Z, 0, -1, 0, {}, txc[4], txc[5]),
		video::S3DVertex(max.X, min.Y, min.Z, 0, -1, 0, {}, txc[6], txc[5]),
		video::S3DVertex(max.X, min.Y, max.Z, 0, -1, 0, {}, txc[6], txc[7]),
		video::S3DVertex(min.X, min.Y, max.Z, 0, -1, 0, {}, txc[4], txc[7]),
		// right
		video::S3DVertex(max.X, max.Y, min.Z, 1, 0, 0, {}, txc[ 8], txc[9]),
		video::S3DVertex(max.X, max.Y, max.Z, 1, 0, 0, {}, txc[10], txc[9]),
		video::S3DVertex(max.X, min.Y, max.Z, 1, 0, 0, {}, txc[10], txc[11]),
		video::S3DVertex(max.X, min.Y, min.Z, 1, 0, 0, {}, txc[ 8], txc[11]),
		// left
		video::S3DVertex(min.X, max.Y, max.Z, -1, 0, 0, {}, txc[12], txc[13]),
		video::S3DVertex(min.X, max.Y, min.Z, -1, 0, 0, {}, txc[14], txc[13]),
		video::S3DVertex(min.X, min.Y, min.Z, -1, 0, 0, {}, txc[14], txc[15]),
		video::S3DVertex(min.X, min.Y, max.Z, -1, 0, 0, {}, txc[12], txc[15]),
		// back
		video::S3DVertex(max.X, max.Y, max.Z, 0, 0, 1, {}, txc[16], txc[17]),
		video::S3DVertex(min.X, max.Y, max.Z, 0, 0, 1, {}, txc[18], txc[17]),
		video::S3DVertex(min.X, min.Y, max.Z, 0, 0, 1, {}, txc[18], txc[19]),
		video::S3DVertex(max.X, min.Y, max.Z, 0, 0, 1, {}, txc[16], txc[19]),
		// front
		video::S3DVertex(min.X, max.Y, min.Z, 0, 0, -1, {}, txc[20], txc[21]),
		video::S3DVertex(max.X, max.Y, min.Z, 0, 0, -1, {}, txc[22], txc[21]),
		video::S3DVertex(max.X, min.Y, min.Z, 0, 0, -1, {}, txc[22], txc[23]),
		video::S3DVertex(min.X, min.Y, min.Z, 0, 0, -1, {}, txc[20], txc[23]),
	}};

	for (int face = 0; face < 6; face++) {
		int tileindex = MYMIN(face, tilecount - 1);
		const TileSpec &tile = tiles[tileindex];
		for (int j = 0; j < 4; j++) {
			video::S3DVertex &vertex = vertices[face * 4 + j];
			v2f &tcoords = vertex.TCoords;
			switch (tile.rotation) {
			case TileRotation::None:
				break;
			case TileRotation::R90:
				tcoords.set(1 - tcoords.Y, tcoords.X);
				break;
			case TileRotation::R180:
				tcoords.set(1 - tcoords.X, 1 - tcoords.Y);
				break;
			case TileRotation::R270:
				tcoords.set(tcoords.Y, 1 - tcoords.X);
				break;
			}

			if (tile.world_aligned)
				tcoords = worldAlignedUV(face, tcoords, alignment, tile.layers[0].scale);
		}
	}

	return vertices;
}

enum class QuadDiagonal {
	Diag02,
	Diag13,
};

// Create a cuboid with custom lighting.
//  tiles     - the tiles (materials) to use (for all 6 faces)
//  tilecount - number of entries in tiles, 1<=tilecount<=6
//  txc       - texture coordinates - this is a list of texture coordinates
//              for the opposite corners of each face - therefore, there
//              should be (2+2)*6=24 values in the list. The order of
//              the faces in the list is up-down-right-left-back-front
//              if nullptr use standard [0,1] coords
//              (compatible with ContentFeatures).
//  mask      - a bit mask that suppresses drawing of tiles.
//              tile i will not be drawn if mask & (1 << i) is 1
//  face_lighter(int face, video::S3DVertex vertices[4]) -> QuadDiagonal -
//              a callback that will be called for each face drawn to setup vertex colors,
//              and to choose diagonal to split the quad at.
template <typename Fn>
void MapblockMeshGenerator::drawCuboid(const aabb3f &box,
		const TileSpec *tiles, int tilecount, const f32 *txc, u8 mask, Fn &&face_lighter)
{
	assert(tilecount >= 1 && tilecount <= 6); // pre-condition

	auto vertices = setupCuboidVertices(box, txc, tiles, tilecount, cur_node.p);

	for (int k = 0; k < 6; ++k) {
		if (mask & (1 << k))
			continue;
		QuadDiagonal diagonal = face_lighter(k, &vertices[4 * k]);
		const u16 *indices = diagonal == QuadDiagonal::Diag13 ? quad_indices_13 : quad_indices_02;
		int tileindex = MYMIN(k, tilecount - 1);
		collector->append(tiles[tileindex], &vertices[4 * k], 4, indices, 6);
	}
}

/*
	Calculate non-smooth lighting at face of node.
	Single light bank.
*/
static u8 getFaceLight(enum LightBank bank, MapNode n, MapNode n2, const NodeDefManager *ndef)
{
	ContentLightingFlags f1 = ndef->getLightingFlags(n);
	ContentLightingFlags f2 = ndef->getLightingFlags(n2);

	u8 light;
	u8 l1 = n.getLight(bank, f1);
	u8 l2 = n2.getLight(bank, f2);
	light = std::max(l1, l2);

	// Boost light level for light sources
	u8 light_source = std::max(f1.light_source, f2.light_source);
	light = std::max(light, light_source);

	return decode_light(light);
}

/*
	Calculate non-smooth lighting at face of node.
	Both light banks.
*/
static LightPair getFaceLight(MapNode n, MapNode n2, const NodeDefManager *ndef)
{
	u8 day = getFaceLight(LIGHTBANK_DAY, n, n2, ndef);
	u8 night = getFaceLight(LIGHTBANK_NIGHT, n, n2, ndef);
	return LightPair(day, night);
}

/*
	Terraverse (sprint 85): far off, ground in coarser steps. A drawn mesh's
	quads merge runs of one height or one fill, so ground in steps of `g`
	sixteenths is far fewer quads than in sixteenths, and looks the same
	from there.
*/
// A fine riser this many sixteenths high, or lower, is a gentle slope's: drawn with
// the top's texture (drawGround's risers)
static constexpr int GENTLE_RISE = 2;

// Each g³ of sixteenths filled where at least half of it is.
static shape::Shape coarsen(const shape::Shape &s, int g)
{
	using shape::STEPS;
	shape::Shape out;
	for (s16 y = 0; y < STEPS; y += g)
		for (s16 z = 0; z < STEPS; z += g)
			for (s16 x = 0; x < STEPS; x += g) {
				int n = 0;
				for (s16 a = 0; a < g; a++)
					for (s16 b = 0; b < g; b++)
						for (s16 c = 0; c < g; c++)
							n += s.has(v3s16(x + a, y + b, z + c));
				if (2 * n < g * g * g)
					continue;
				for (s16 a = 0; a < g; a++)
					for (s16 b = 0; b < g; b++)
						for (s16 c = 0; c < g; c++)
							out.set(v3s16(x + a, y + b, z + c), true);
			}
	return out;
}

// What's drawn of a cut node at a mesh's detail (far off, coarser: coarsen), the shape itself where coarsening leaves
// it as it is (held at quarters, at a detail no coarser than a quarter).
static shape::Shape coarse(const shape::Shape &s, int detail)
{
	return detail > 1 && (s.finer() || detail > shape::QUARTER) ? coarsen(s, detail) : s;
}

// Whether a shape fills its whole side toward tile_dirs[face] (0 +y, 1 -y, 2 +x, 3 -x, 4 +z, 5 -z), so what's across
// that side shows nothing of it there (sprint 202: the face of a whole block under a cut floor).
static bool fills(const shape::Shape &s, int face)
{
	using shape::STEPS;
	if (const std::optional<uint64_t> q = s.finer() ? std::nullopt : s.quarters()) {
		// the quarters on that side: a 4 × 4 of bits, each (y * 4 + z) * 4 + x
		uint64_t side = 0;
		for (int a = 0; a < shape::QUARTERS; a++)
			for (int b = 0; b < shape::QUARTERS; b++) {
				// the side's own two axes: (x, z) on y's, (y, z) on x's, (x, y) on z's
				const int i = shape::QUARTERS - 1, axis = face / 2;
				const int x = axis == 0 ? a : face == 2 ? i : face == 3 ? 0 : a;
				const int y = axis == 0 ? (face == 0 ? i : 0) : axis == 1 ? a : b;
				const int z = axis == 2 ? (face == 4 ? i : 0) : b;
				side |= uint64_t(1) << ((y * shape::QUARTERS + z) * shape::QUARTERS + x);
			}
		return (*q & side) == side;
	}
	// rows of sixteenths: on y's side or z's, each row of it whole; on x's, each row's end bit
	if (face == 2 || face == 3) {
		const int bit = face == 2 ? STEPS - 1 : 0;
		for (int y = 0; y < STEPS; y++)
			for (int z = 0; z < STEPS; z++)
				if (!(s.row(y, z) >> bit & 1))
					return false;
		return true;
	}
	for (int a = 0; a < STEPS; a++) {
		const uint16_t r = face == 0 ? s.row(STEPS - 1, a) : face == 1 ? s.row(0, a) : face == 4 ? s.row(a, STEPS - 1) : s.row(a, 0);
		if (r != 0xFFFF)
			return false;
	}
	return true;
}

/*
	Calculate smooth lighting at the XYZ- corner of p.
	Both light banks
*/
// (shape_at: the generator's cut nodes by the area's index, MapblockMeshGenerator::m_shape_at)
static LightPair getSmoothLightCorner(const v3s16 &p,
		const v3s16 &corner, MeshMakeData *data, const std::vector<const shape::Shape *> &shape_at)
{
	const NodeDefManager *ndef = data->m_nodedef;
	const VoxelArea &area = data->m_vmanip.m_area;
	const auto cutShape = [&](v3s16 q) {
		if (shape_at.empty())
			return false;
		return area.contains(q) ? shape_at[(size_t)area.index(q)] != nullptr : data->m_shapes.count(q) > 0;
	};

	assert(data->m_smooth_lighting);

	const std::array<v3s16,8> dirs {
		// Always shine light
		v3s16(0,0,0),
		v3s16(corner.X,0,0),
		v3s16(0,corner.Y,0),
		v3s16(0,0,corner.Z),

		// Can be obstructed
		v3s16(corner.X,corner.Y,0),
		v3s16(corner.X,0,corner.Z),
		v3s16(0,corner.Y,corner.Z),
		v3s16(corner.X,corner.Y,corner.Z)
	};

	u16 ambient_occlusion = 0;
	u16 light_count = 0;
	u8 light_source_max = 0;
	u16 light_day = 0;
	u16 light_night = 0;
	bool direct_sunlight = false;

	auto add_node = [&] (u8 i, bool obstructed = false) -> bool {
		if (obstructed) {
			ambient_occlusion++;
			return false;
		}
		v3s16 q = p + dirs[i];
		MapNode n = data->m_vmanip.getNodeNoExNoEmerge(q);
		if (n.getContent() == CONTENT_IGNORE)
			return true;
		// Terraverse: a cut node (shape::Shape) is mostly open, but the
		// lighting keeps no light in it (it's its material's, solid): what
		// it lets through is the light above it, as if it weren't there
		if (cutShape(q)) { // (by the area's index: a hash lookup each of a corner's eight was a cut floor's light)
			do
				n = data->m_vmanip.getNodeNoExNoEmerge(q += v3s16(0, 1, 0));
			while (cutShape(q));
			if (n.getContent() == CONTENT_IGNORE)
				return true;
		}
		// smoothed ground too (loose, open over it: drawn lower than its
		// cell): counted solid, sand pushed up beside a rut shaded its
		// floor half dark
		if (ndef->get(n).loose) {
			const MapNode over = data->m_vmanip.getNodeNoExNoEmerge(q + v3s16(0, 1, 0));
			if (over.getContent() != CONTENT_IGNORE && !ndef->get(over).walkable)
				n = over;
		}
		const ContentFeatures &f = ndef->get(n);

		light_source_max = std::max(light_source_max, f.light_source);
		// Check f.solidness because fast-style leaves look better this way
		if (f.param_type == CPT_LIGHT && NDT_solidness[f.drawtype] != 2) {
			const auto lf = f.getLightingFlags();
			u8 light_level_day = n.getLight(LIGHTBANK_DAY, lf);
			u8 light_level_night = n.getLight(LIGHTBANK_NIGHT, lf);
			if (light_level_day == LIGHT_SUN)
				direct_sunlight = true;
			light_day += decode_light(light_level_day);
			light_night += decode_light(light_level_night);
			light_count++;
		} else {
			ambient_occlusion++;
		}
		return f.light_propagates;
	};

	bool obstructed[4] = { true, true, true, true };
	add_node(0);
	bool opaque1 = !add_node(1);
	bool opaque2 = !add_node(2);
	bool opaque3 = !add_node(3);
	obstructed[0] = opaque1 && opaque2;
	obstructed[1] = opaque1 && opaque3;
	obstructed[2] = opaque2 && opaque3;
	for (u8 k = 0; k < 3; ++k)
		if (add_node(k + 4, obstructed[k]))
			obstructed[3] = false;
	if (add_node(7, obstructed[3])) { // wrap light around nodes
		ambient_occlusion -= 3;
		for (u8 k = 0; k < 3; ++k)
			add_node(k + 4, !obstructed[k]);
	}

	if (light_count == 0) {
		light_day = light_night = 0;
	} else {
		light_day /= light_count;
		light_night /= light_count;
	}

	// boost direct sunlight, if any
	if (direct_sunlight)
		light_day = 0xFF;

	// Boost brightness around light sources
	bool skip_ambient_occlusion_day = false;
	if (decode_light(light_source_max) >= light_day) {
		light_day = decode_light(light_source_max);
		skip_ambient_occlusion_day = true;
	}

	bool skip_ambient_occlusion_night = false;
	if(decode_light(light_source_max) >= light_night) {
		light_night = decode_light(light_source_max);
		skip_ambient_occlusion_night = true;
	}

	if (ambient_occlusion > 4) {
		float light_amount; // gamma space multiplier
		if (ambient_occlusion == 5)
			light_amount = std::pow(0.75f, data->m_ao_gamma_inv);
		else if (ambient_occlusion == 6)
			light_amount = std::pow(0.5f, data->m_ao_gamma_inv);
		else // >= 7
			light_amount = std::pow(0.25f, data->m_ao_gamma_inv);

		if (!skip_ambient_occlusion_day)
			light_day = rangelim(core::round32(
					light_day * light_amount), 0, 255);
		if (!skip_ambient_occlusion_night)
			light_night = rangelim(core::round32(
					light_night * light_amount), 0, 255);
	}

	return LightPair((u8)light_day, (u8)light_night);
}

// Gets the base lighting values for a node
void MapblockMeshGenerator::getSmoothLightFrame(s16 lift)
{
	for (int k = 0; k < 8; ++k)
		cur_node.lframe.sunlight[k] = false;
	for (int k = 0; k < 8; ++k) {
		LightPair light = getSmoothLightCorner(blockpos_nodes + cur_node.p + v3s16(0, lift, 0), light_dirs[k], data, m_shape_at);
		cur_node.lframe.lightsDay[k] = light.lightDay;
		cur_node.lframe.lightsNight[k] = light.lightNight;
		// If there is direct sunlight and no ambient occlusion at some corner,
		// mark the vertical edge (top and bottom corners) containing it.
		if (light.lightDay == 255) {
			cur_node.lframe.sunlight[k] = true;
			cur_node.lframe.sunlight[k ^ 2] = true;
		}
	}
}

// Calculates vertex light level
//  vertex_pos - vertex position in the node (coordinates are clamped to [0.0, 1.0] or so)
LightInfo MapblockMeshGenerator::blendLight(const v3f &vertex_pos)
{
	// Light levels at (logical) node corners are known. Here,
	// trilinear interpolation is used to calculate light level
	// at a given point in the node.
	f32 x = core::clamp(vertex_pos.X / BS + 0.5, 0.0 - SMOOTH_LIGHTING_OVERSIZE, 1.0 + SMOOTH_LIGHTING_OVERSIZE);
	f32 y = core::clamp(vertex_pos.Y / BS + 0.5, 0.0 - SMOOTH_LIGHTING_OVERSIZE, 1.0 + SMOOTH_LIGHTING_OVERSIZE);
	f32 z = core::clamp(vertex_pos.Z / BS + 0.5, 0.0 - SMOOTH_LIGHTING_OVERSIZE, 1.0 + SMOOTH_LIGHTING_OVERSIZE);
	f32 lightDay = 0.0; // daylight
	f32 lightNight = 0.0;
	f32 lightBoosted = 0.0; // daylight + direct sunlight, if any
	for (int k = 0; k < 8; ++k) {
		f32 dx = (k & 4) ? x : 1 - x;
		f32 dy = (k & 2) ? y : 1 - y;
		f32 dz = (k & 1) ? z : 1 - z;
		// Use direct sunlight (255), if any; use daylight otherwise.
		f32 light_boosted = cur_node.lframe.sunlight[k] ? 255 : cur_node.lframe.lightsDay[k];
		lightDay += dx * dy * dz * cur_node.lframe.lightsDay[k];
		lightNight += dx * dy * dz * cur_node.lframe.lightsNight[k];
		lightBoosted += dx * dy * dz * light_boosted;
	}
	return LightInfo{lightDay, lightNight, lightBoosted};
}

// Calculates vertex color to be used in mapblock mesh
//  vertex_pos - vertex position in the node (coordinates are clamped to [0.0, 1.0] or so)
video::SColor MapblockMeshGenerator::blendLightColor(const v3f &vertex_pos)
{
	LightInfo light = blendLight(vertex_pos);
	return encode_light(light.getPair(), cur_node.f->light_source);
}

video::SColor MapblockMeshGenerator::blendLightColor(const v3f &vertex_pos,
	const v3f &vertex_normal)
{
	LightInfo light = blendLight(vertex_pos);
	video::SColor color = encode_light(light.getPair(MYMAX(0.0f, vertex_normal.Y)),
			cur_node.f->light_source);
	return color;
}

void MapblockMeshGenerator::generateCuboidTextureCoords(const aabb3f &box, f32 *coords)
{
	// Generate texture coords which are aligned to coords of a solid nodes
	f32 tx1 = (box.MinEdge.X / BS) + 0.5f;
	f32 ty1 = (box.MinEdge.Y / BS) + 0.5f;
	f32 tz1 = (box.MinEdge.Z / BS) + 0.5f;
	f32 tx2 = (box.MaxEdge.X / BS) + 0.5f;
	f32 ty2 = (box.MaxEdge.Y / BS) + 0.5f;
	f32 tz2 = (box.MaxEdge.Z / BS) + 0.5f;
	f32 txc[24] = {
		    tx1, 1 - tz2,     tx2, 1 - tz1, // up
		    tx1,     tz1,     tx2,     tz2, // down
		    tz1, 1 - ty2,     tz2, 1 - ty1, // right
		1 - tz2, 1 - ty2, 1 - tz1, 1 - ty1, // left
		1 - tx2, 1 - ty2, 1 - tx1, 1 - ty1, // back
		    tx1, 1 - ty2,     tx2, 1 - ty1, // front
	};
	for (int i = 0; i != 24; ++i)
		coords[i] = txc[i];
}

static inline QuadDiagonal getSmoothLightingQuadDiagonal(const LightPair (&lights)[4])
{
	auto lightDiff = [] (const LightPair a, const LightPair b) {
		return abs(a.lightDay - b.lightDay) + abs(a.lightNight - b.lightNight);
	};

	if (lightDiff(lights[1], lights[3]) < lightDiff(lights[0], lights[2]))
		return QuadDiagonal::Diag13;
	return QuadDiagonal::Diag02;
}

void MapblockMeshGenerator::drawAutoLightedCuboid(aabb3f box, const TileSpec &tile,
		const f32 *txc, u8 mask)
{
	drawAutoLightedCuboid(box, &tile, 1, txc, mask);
}

void MapblockMeshGenerator::drawAutoLightedCuboid(aabb3f box,
		const TileSpec *tiles, int tile_count, const f32 *txc, u8 mask)
{
	bool scale = std::fabs(cur_node.f->visual_scale - 1.0f) > 1e-3f;
	f32 dx1 = box.MinEdge.X;
	f32 dy1 = box.MinEdge.Y;
	f32 dz1 = box.MinEdge.Z;
	f32 dx2 = box.MaxEdge.X;
	f32 dy2 = box.MaxEdge.Y;
	f32 dz2 = box.MaxEdge.Z;
	if (scale) {
		box.MinEdge *= cur_node.f->visual_scale;
		box.MaxEdge *= cur_node.f->visual_scale;
	}
	box.MinEdge += cur_node.origin;
	box.MaxEdge += cur_node.origin;
	if (data->m_smooth_lighting) {
		LightInfo lights[8];
		for (int j = 0; j < 8; ++j) {
			v3f d;
			d.X = (j & 4) ? dx2 : dx1;
			d.Y = (j & 2) ? dy2 : dy1;
			d.Z = (j & 1) ? dz2 : dz1;
			lights[j] = blendLight(d);
		}

		drawCuboid(box, tiles, tile_count, txc, mask, [&] (int face, video::S3DVertex vertices[4]) {
			LightPair final_lights[4];
			for (int j = 0; j < 4; j++) {
				video::S3DVertex &vertex = vertices[j];
				final_lights[j] = lights[light_indices[face][j]].getPair(MYMAX(0.0f, vertex.Normal.Y));
				vertex.Color = encode_light(final_lights[j], cur_node.f->light_source);
			}
			return getSmoothLightingQuadDiagonal(final_lights);
		});
	} else {
		drawCuboid(box, tiles, tile_count, txc, mask, [&] (int face, video::S3DVertex vertices[4]) {
			video::SColor color = cur_node.lcolor;
			for (int j = 0; j < 4; j++) {
				video::S3DVertex &vertex = vertices[j];
				vertex.Color = color;
			}
			return QuadDiagonal::Diag02;
		});
	}
}

template <bool LIQUID>
void MapblockMeshGenerator::drawSolidNode()
{
	u8 faces = 0; // k-th bit will be set if k-th face is to be drawn.
	TileSpec tiles[6];
	u16 lights[6];
	content_t n1 = cur_node.n.getContent();
	v3s16 p1 = blockpos_nodes + cur_node.p;

	auto add_face = [&] (int face, const MapNode &neighbor, bool backface_culling) {
		faces |= 1 << face;
		getTile(tile_dirs[face], &tiles[face]);
		for (auto &layer : tiles[face].layers) {
			if (backface_culling)
				layer.material_flags |= MATERIAL_FLAG_BACKFACE_CULLING;
		}
		if (!data->m_smooth_lighting) {
			// Terraverse: across a cut node, the light above it (see getSmoothLightCorner)
			v3s16 q = p1 + tile_dirs[face];
			MapNode lit = neighbor;
			while (cutShape(q))
				lit = data->m_vmanip.getNodeNoExNoEmerge(q += v3s16(0, 1, 0));
			lights[face] = getFaceLight(cur_node.n, lit, nodedef);
		}
	};

	// For a waving liquid source, keep the top face even when a solid node
	// is directly above: wave animation can pull the surface down and expose
	// a gap where the face was culled. Also keep backface culling off so the
	// face is visible from below e.g. looking up from underwater.
	// Submerged solids surrounded by liquid or other solid nodes on all sides are excluded.
	auto add_waving_liquid_top_face =
				[&] (const v3s16 &p2, const MapNode &neighbor, content_t n2) -> bool {
		const ContentFeatures &f2 = nodedef->get(n2);
		if (cur_node.f->sameLiquidRender(f2))
			return false;
		static constexpr v3s16 h_dirs[4] = {
			v3s16(1,0,0), v3s16(-1,0,0), v3s16(0,0,1), v3s16(0,0,-1)
		};
		for (const v3s16 &d : h_dirs) {
			const ContentFeatures &f_side =
					nodedef->get(data->m_vmanip.getNodeRefUnsafeCheckFlags(p2 + d));

			bool side_is_translucent =
				!(NDT_solidness[f_side.drawtype] || NDT_visual_solidness[f_side.drawtype]);
			bool side_is_same_flowing_liquid =
				f_side.drawtype == NDT_FLOWINGLIQUID && cur_node.f->sameLiquidRender(f_side);

			// Draw the top face as soon there's a translucent node diagonally above to
			// avoid visual gaps in the liquid surface
			if (side_is_translucent && !side_is_same_flowing_liquid) {
				add_face(0, neighbor, false);
				return true;
			}
		}
		return false; // May still draw the face and with backface culling
	};

	// Terraverse: smoothed ground draws its own top and sides; its bottom is the cube's
	const ground::Top *shape = nullptr;
	if constexpr (!LIQUID)
		shape = groundTop(p1);

	for (int face = 0; face < 6; face++) {
		if (shape && face != 1)
			continue;
		v3s16 p2 = p1 + tile_dirs[face];
		MapNode neighbor = data->m_vmanip.getNodeRefUnsafeCheckFlags(p2);
		content_t n2 = neighbor.getContent();
		// Terraverse: a cut node, or smoothed ground (a top, a slice of the
		// field), covers only some of the face: a whole block beside a
		// slice shows its side over the field, or the sky shows through
		if (const shape::Shape *cut = cutShape(p2)) {
			// (unless it's solid and fills its side against this face: under a cut floor, the face is hidden)
			if (!(NDT_solidness[nodedef->get(n2).drawtype] == 2 && fills(*cut, face ^ 1)))
				add_face(face, neighbor, !LIQUID);
			continue;
		}
		if (!LIQUID && !shape && groundTop(p2)) {
			add_face(face, neighbor, !LIQUID);
			continue;
		}
		if (n2 == n1)
			continue;
		if (n2 == CONTENT_IGNORE)
			continue;
		if constexpr (LIQUID) {
			if (face == 0 && cur_node.f->waving == 3 && data->m_enable_waving_water
					&& add_waving_liquid_top_face(p2, neighbor, n2))
				continue;
		}

		bool backface_culling = !LIQUID;
		if (n2 != CONTENT_AIR) {
			const ContentFeatures &f2 = nodedef->get(n2);
			if (NDT_solidness[f2.drawtype] == 2)
				continue;
			if constexpr (LIQUID) {
				if (cur_node.f->sameLiquidRender(f2))
					continue;
				backface_culling = NDT_solidness[f2.drawtype]
						|| NDT_visual_solidness[f2.drawtype];
			}
		}
		add_face(face, neighbor, backface_culling);
	}
	// (unless its top's drawn from the block's heights: march::Field)
	const s32 side = data->m_side_length;
	if (shape && !(m_taken && (*m_taken)[(cur_node.p.Z * side + cur_node.p.Y) * side + cur_node.p.X])) {
		m_used_detail = true;
		drawGround(data->m_detail > 1 ? detail::coarsen(*shape, data->m_detail) : *shape);
	}
	if (!faces)
		return;
	u8 mask = faces ^ 0b0011'1111; // k-th bit is set if k-th face is to be *omitted*, as expected by cuboid drawing functions.
	auto box = aabb3f(v3f(-0.5 * BS), v3f(0.5 * BS));
	box.MinEdge += cur_node.origin;
	box.MaxEdge += cur_node.origin;
	if (data->m_smooth_lighting) {
		LightPair lights[6][4];
		for (int face = 0; face < 6; ++face) {
			if (mask & (1 << face))
				continue;
			if constexpr (LIQUID) {
				for (int k = 0; k < 4; k++) {
					const v3s16 corner = light_dirs[light_indices[face][k]];
					lights[face][k] = getSmoothLightCorner(p1, corner, data, m_shape_at);
				}
			} else {
				// Solid nodes (usually) obstruct light, so take the light from
				// the (non-solid) neighbor node.
				const v3s16 &face_dir = tile_dirs[face];
				v3s16 p2 = p1 + face_dir;
				for (int k = 0; k < 4; k++) {
					const v3s16 corner = light_dirs[light_indices[face][k]] - 2 * face_dir;
					lights[face][k] = getSmoothLightCorner(p2, corner, data, m_shape_at);
				}
			}
		}

		drawCuboid(box, tiles, 6, nullptr, mask, [&] (int face, video::S3DVertex vertices[4]) {
			const auto &face_lights = lights[face];
			for (int j = 0; j < 4; j++) {
				video::S3DVertex &vertex = vertices[j];
				vertex.Color = encode_light(face_lights[j], cur_node.f->light_source);
			}
			return getSmoothLightingQuadDiagonal(face_lights);
		});
	} else {
		drawCuboid(box, tiles, 6, nullptr, mask, [&] (int face, video::S3DVertex vertices[4]) {
			video::SColor color = encode_light(lights[face], cur_node.f->light_source);
			for (int j = 0; j < 4; j++) {
				video::S3DVertex &vertex = vertices[j];
				vertex.Color = color;
			}
			return QuadDiagonal::Diag02;
		});
	}
}

u8 MapblockMeshGenerator::getNodeBoxMask(aabb3f box, u8 solid_neighbors, u8 sametype_neighbors) const
{
	const f32 NODE_BOUNDARY = 0.5 * BS;

	// For an oversized nodebox, return immediately
	if (box.MaxEdge.X > NODE_BOUNDARY ||
			box.MinEdge.X < -NODE_BOUNDARY ||
			box.MaxEdge.Y >  NODE_BOUNDARY ||
			box.MinEdge.Y < -NODE_BOUNDARY ||
			box.MaxEdge.Z >  NODE_BOUNDARY ||
			box.MinEdge.Z < -NODE_BOUNDARY)
		return 0;

	// We can skip faces at node boundary if the matching neighbor is solid
	u8 solid_mask =
			(box.MaxEdge.Y == NODE_BOUNDARY  ?  1 : 0) |
			(box.MinEdge.Y == -NODE_BOUNDARY ?  2 : 0) |
			(box.MaxEdge.X == NODE_BOUNDARY  ?  4 : 0) |
			(box.MinEdge.X == -NODE_BOUNDARY ?  8 : 0) |
			(box.MaxEdge.Z == NODE_BOUNDARY  ? 16 : 0) |
			(box.MinEdge.Z == -NODE_BOUNDARY ? 32 : 0);

	u8 sametype_mask = 0;
	if (cur_node.f->alpha == AlphaMode::ALPHAMODE_OPAQUE) {
		// In opaque nodeboxes, faces on opposite sides can cancel
		// each other out if there is a matching neighbor of the same type
		sametype_mask =
				((solid_mask & 3) == 3 ? 3 : 0) |
				((solid_mask & 12) == 12 ? 12 : 0) |
				((solid_mask & 48) == 48 ? 48 : 0);
	}

	// Combine masks with actual neighbors to get the faces to be skipped
	return (solid_mask & solid_neighbors) | (sametype_mask & sametype_neighbors);
}


void MapblockMeshGenerator::prepareLiquidNodeDrawing()
{
	getSpecialTile(0, &cur_liquid.tile_top);
	getSpecialTile(1, &cur_liquid.tile);

	MapNode ntop    = data->m_vmanip.getNodeRefUnsafeCheckFlags(
			blockpos_nodes + cur_node.p + v3s16(0,  1, 0));
	MapNode nbottom = data->m_vmanip.getNodeRefUnsafeCheckFlags(
			blockpos_nodes + cur_node.p + v3s16(0, -1, 0));
	cur_liquid.c_flowing = cur_node.f->liquid_alternative_flowing_id;
	cur_liquid.c_source = cur_node.f->liquid_alternative_source_id;
	cur_liquid.top_is_same_liquid = (ntop.getContent() == cur_liquid.c_flowing)
			|| (ntop.getContent() == cur_liquid.c_source);
	cur_liquid.draw_bottom = (nbottom.getContent() != cur_liquid.c_flowing)
			&& (nbottom.getContent() != cur_liquid.c_source);
	if (cur_liquid.draw_bottom) {
		const ContentFeatures &f2 = nodedef->get(nbottom.getContent());
		if (NDT_solidness[f2.drawtype] > 1)
			cur_liquid.draw_bottom = false;
	}

	if (data->m_smooth_lighting)
		return; // don't need to pre-compute anything in this case

	auto light = LightPair(getInteriorLight(cur_node.n, 0, nodedef));
	if (cur_node.f->light_source != 0) {
		// If this liquid emits light and doesn't contain light, draw
		// it at what it emits, for an increased effect
		u8 e = decode_light(cur_node.f->light_source);
		light = LightPair(std::max(e, light.lightDay),
				std::max(e, light.lightNight));
	} else if (nodedef->getLightingFlags(ntop).has_light) {
		// Otherwise, use the light of the node on top if possible
		light = LightPair(getInteriorLight(ntop, 0, nodedef));
	}

	cur_liquid.color_top = encode_light(light, cur_node.f->light_source);
	cur_node.lcolor = encode_light(light, cur_node.f->light_source);
}

void MapblockMeshGenerator::getLiquidNeighborhood()
{
	u8 range = rangelim(nodedef->get(cur_liquid.c_flowing).liquid_range, 1, 8);

	for (int w = -1; w <= 1; w++)
	for (int u = -1; u <= 1; u++) {
		LiquidData::NeighborData &neighbor = cur_liquid.neighbors[w + 1][u + 1];
		v3s16 p2 = cur_node.p + v3s16(u, 0, w);
		MapNode n2 = data->m_vmanip.getNodeRefUnsafeCheckFlags(blockpos_nodes + p2);
		neighbor.content = n2.getContent();
		neighbor.level = -0.5f;
		neighbor.is_same_liquid = false;
		neighbor.top_is_same_liquid = false;

		if (neighbor.content == CONTENT_IGNORE)
			continue;

		if (neighbor.content == cur_liquid.c_source) {
			neighbor.is_same_liquid = true;
			neighbor.level = 0.5f;
		} else if (neighbor.content == cur_liquid.c_flowing) {
			neighbor.is_same_liquid = true;
			u8 liquid_level = (n2.param2 & LIQUID_LEVEL_MASK);
			if (liquid_level <= LIQUID_LEVEL_MAX + 1 - range)
				liquid_level = 0;
			else
				liquid_level -= (LIQUID_LEVEL_MAX + 1 - range);
			neighbor.level = (-0.5f + (liquid_level + 0.5f) / range);
		}

		// Check node above neighbor.
		// NOTE: This doesn't get executed if neighbor
		//       doesn't exist
		p2.Y++;
		n2 = data->m_vmanip.getNodeRefUnsafeCheckFlags(blockpos_nodes + p2);
		if (n2.getContent() == cur_liquid.c_source || n2.getContent() == cur_liquid.c_flowing)
			neighbor.top_is_same_liquid = true;
	}
}

void MapblockMeshGenerator::calculateCornerLevels()
{
	for (int k = 0; k < 2; k++)
	for (int i = 0; i < 2; i++)
		cur_liquid.corner_levels[k][i] = getCornerLevel(i, k);
}

f32 MapblockMeshGenerator::getCornerLevel(int i, int k) const
{
	float sum = 0;
	int count = 0;
	int air_count = 0;
	for (int dk = 0; dk < 2; dk++)
	for (int di = 0; di < 2; di++) {
		const LiquidData::NeighborData &neighbor_data = cur_liquid.neighbors[k + dk][i + di];
		content_t content = neighbor_data.content;

		// If top is liquid, draw starting from top of node
		if (neighbor_data.top_is_same_liquid)
			return 0.5f;

		// Source always has the full height
		if (content == cur_liquid.c_source)
			return 0.5f;

		// Flowing liquid has level information
		if (content == cur_liquid.c_flowing) {
			sum += neighbor_data.level;
			count++;
		} else if (content == CONTENT_AIR) {
			air_count++;
		}
	}
	if (air_count >= 2)
		return -0.5f + 0.2f / BS;
	if (count > 0)
		return sum / count;
	return 0;
}

namespace {
	struct LiquidFaceDesc {
		v3s16 dir; // XZ
		v3s16 p[2]; // XZ only; 1 means +, 0 means -
	};
	struct UV {
		int u, v;
	};
	static const LiquidFaceDesc liquid_base_faces[4] = {
		{v3s16( 1, 0,  0), {v3s16(1, 0, 1), v3s16(1, 0, 0)}},
		{v3s16(-1, 0,  0), {v3s16(0, 0, 0), v3s16(0, 0, 1)}},
		{v3s16( 0, 0,  1), {v3s16(0, 0, 1), v3s16(1, 0, 1)}},
		{v3s16( 0, 0, -1), {v3s16(1, 0, 0), v3s16(0, 0, 0)}},
	};
	static const UV liquid_base_vertices[4] = {
		{0, 1},
		{1, 1},
		{1, 0},
		{0, 0}
	};
}

void MapblockMeshGenerator::drawLiquidSides()
{
	for (const auto &face : liquid_base_faces) {
		const LiquidData::NeighborData &neighbor = cur_liquid.neighbors[face.dir.Z + 1][face.dir.X + 1];

		// No face between nodes of the same liquid, unless there is node
		// at the top to which it should be connected. Again, unless the face
		// there would be inside the liquid
		if (neighbor.is_same_liquid) {
			if (!cur_liquid.top_is_same_liquid)
				continue;
			if (neighbor.top_is_same_liquid)
				continue;
		}

		const ContentFeatures &neighbor_features = nodedef->get(neighbor.content);
		// Don't draw face if neighbor is blocking the view
		if (NDT_solidness[neighbor_features.drawtype] == 2)
			continue;

		video::S3DVertex vertices[4];
		for (int j = 0; j < 4; j++) {
			const UV &vertex = liquid_base_vertices[j];
			const v3s16 &base = face.p[vertex.u];
			float v = vertex.v;

			v3f pos;
			pos.X = (base.X - 0.5f) * BS;
			pos.Z = (base.Z - 0.5f) * BS;
			if (vertex.v) {
				pos.Y = (neighbor.is_same_liquid ? cur_liquid.corner_levels[base.Z][base.X] : -0.5f) * BS;
			} else if (cur_liquid.top_is_same_liquid) {
				pos.Y = 0.5f * BS;
			} else {
				pos.Y = cur_liquid.corner_levels[base.Z][base.X] * BS;
				v += 0.5f - cur_liquid.corner_levels[base.Z][base.X];
			}

			video::SColor color;
			if (data->m_smooth_lighting)
				color = blendLightColor(pos);
			else
				color = cur_node.lcolor;

			pos += cur_node.origin;

			vertices[j] = video::S3DVertex(pos.X, pos.Y, pos.Z,
					face.dir.X, face.dir.Y, face.dir.Z,
					color,
					vertex.u, v);
		};
		collector->append(cur_liquid.tile, vertices, 4, quad_indices, 6);
	}
}

void MapblockMeshGenerator::drawLiquidTop()
{
	// To get backface culling right, the vertices need to go
	// clockwise around the front of the face. And we happened to
	// calculate corner levels in exact reverse order.
	static const int corner_resolve[4][2] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};

	video::S3DVertex vertices[4] = {
		video::S3DVertex(-BS / 2, 0,  BS / 2, 0, 0, 0, cur_liquid.color_top, 0, 1),
		video::S3DVertex( BS / 2, 0,  BS / 2, 0, 0, 0, cur_liquid.color_top, 1, 1),
		video::S3DVertex( BS / 2, 0, -BS / 2, 0, 0, 0, cur_liquid.color_top, 1, 0),
		video::S3DVertex(-BS / 2, 0, -BS / 2, 0, 0, 0, cur_liquid.color_top, 0, 0),
	};

	for (int i = 0; i < 4; i++) {
		int u = corner_resolve[i][0];
		int w = corner_resolve[i][1];

		if (data->m_enable_water_reflections) {
			int x = vertices[i].Pos.X > 0;
			int z = vertices[i].Pos.Z > 0;

			f32 dx = 0.5f * (cur_liquid.neighbors[z][x].level - cur_liquid.neighbors[z][x + 1].level +
				cur_liquid.neighbors[z + 1][x].level - cur_liquid.neighbors[z + 1][x + 1].level);
			f32 dz = 0.5f * (cur_liquid.neighbors[z][x].level - cur_liquid.neighbors[z + 1][x].level +
				cur_liquid.neighbors[z][x + 1].level - cur_liquid.neighbors[z + 1][x + 1].level);

			vertices[i].Normal = v3f(dx, 1., dz).normalize();
		}

		vertices[i].Pos.Y += cur_liquid.corner_levels[w][u] * BS;
		if (data->m_smooth_lighting)
			vertices[i].Color = blendLightColor(vertices[i].Pos);
		vertices[i].Pos += cur_node.origin;
	}

	// Default downwards-flowing texture animation goes from
	// -Z towards +Z, thus the direction is +Z.
	// Rotate texture to make animation go in flow direction
	// Positive if liquid moves towards +Z
	f32 dz = (cur_liquid.corner_levels[0][0] + cur_liquid.corner_levels[0][1]) -
	         (cur_liquid.corner_levels[1][0] + cur_liquid.corner_levels[1][1]);
	// Positive if liquid moves towards +X
	f32 dx = (cur_liquid.corner_levels[0][0] + cur_liquid.corner_levels[1][0]) -
	         (cur_liquid.corner_levels[0][1] + cur_liquid.corner_levels[1][1]);
	v2f tcoord_center(0.5, 0.5);
	v2f tcoord_translate(blockpos_nodes.Z + cur_node.p.Z,
			blockpos_nodes.X + cur_node.p.X);
	v2f dir = v2f(dx, dz).normalize();
	if (dir == v2f{0.0f, 0.0f}) // if corners are symmetrical
		dir = v2f{1.0f, 0.0f};

	// Rotate tcoord_translate around the origin. The X axis turns to dir.
	tcoord_translate.set(
		dir.X * tcoord_translate.X - dir.Y * tcoord_translate.Y,
		dir.Y * tcoord_translate.X + dir.X * tcoord_translate.Y);

	tcoord_translate.X -= floor(tcoord_translate.X);
	tcoord_translate.Y -= floor(tcoord_translate.Y);

	for (video::S3DVertex &vertex : vertices) {
		// Rotate vertex.TCoords around tcoord_center. The X axis turns to dir.
		vertex.TCoords -= tcoord_center;
		vertex.TCoords.set(
			dir.X * vertex.TCoords.X - dir.Y * vertex.TCoords.Y,
			dir.Y * vertex.TCoords.X + dir.X * vertex.TCoords.Y);
		vertex.TCoords += tcoord_center;

		vertex.TCoords += tcoord_translate;

		if (!data->m_enable_water_reflections) {
			vertex.Normal = v3f(dx, 1., dz).normalize();
		}
	}

	std::swap(vertices[0].TCoords, vertices[2].TCoords);

	collector->append(cur_liquid.tile_top, vertices, 4, quad_indices, 6);
}

void MapblockMeshGenerator::drawLiquidBottom()
{
	video::S3DVertex vertices[4] = {
		video::S3DVertex(-BS / 2, -BS / 2, -BS / 2, 0, 0, 0, cur_liquid.color_top, 0, 0),
		video::S3DVertex( BS / 2, -BS / 2, -BS / 2, 0, 0, 0, cur_liquid.color_top, 1, 0),
		video::S3DVertex( BS / 2, -BS / 2,  BS / 2, 0, 0, 0, cur_liquid.color_top, 1, 1),
		video::S3DVertex(-BS / 2, -BS / 2,  BS / 2, 0, 0, 0, cur_liquid.color_top, 0, 1),
	};

	for (int i = 0; i < 4; i++) {
		if (data->m_smooth_lighting)
			vertices[i].Color = blendLightColor(vertices[i].Pos);
		vertices[i].Pos += cur_node.origin;
	}

	collector->append(cur_liquid.tile_top, vertices, 4, quad_indices, 6);
}

void MapblockMeshGenerator::drawLiquidNode()
{
	prepareLiquidNodeDrawing();
	getLiquidNeighborhood();
	calculateCornerLevels();
	drawLiquidSides();
	if (!cur_liquid.top_is_same_liquid)
		drawLiquidTop();
	if (cur_liquid.draw_bottom)
		drawLiquidBottom();
}

void MapblockMeshGenerator::drawGlasslikeNode()
{
	TileSpec tile;
	useTile(&tile, 0, 0, 0);

	for (int face = 0; face < 6; face++) {
		// Check this neighbor
		v3s16 dir = g_6dirs[face];
		v3s16 neighbor_pos = blockpos_nodes + cur_node.p + dir;
		MapNode neighbor = data->m_vmanip.getNodeRefUnsafeCheckFlags(neighbor_pos);
		// Don't make face if neighbor is of same type
		if (neighbor.getContent() == cur_node.n.getContent())
			continue;
		// Face at Z-
		v3f vertices[4] = {
			v3f(-BS / 2,  BS / 2, -BS / 2),
			v3f( BS / 2,  BS / 2, -BS / 2),
			v3f( BS / 2, -BS / 2, -BS / 2),
			v3f(-BS / 2, -BS / 2, -BS / 2),
		};

		for (v3f &vertex : vertices) {
			switch (face) {
				case D6D_ZP:
					vertex.rotateXZBy(180); break;
				case D6D_YP:
					vertex.rotateYZBy( 90); break;
				case D6D_XP:
					vertex.rotateXZBy( 90); break;
				case D6D_ZN:
					vertex.rotateXZBy(  0); break;
				case D6D_YN:
					vertex.rotateYZBy(-90); break;
				case D6D_XN:
					vertex.rotateXZBy(-90); break;
			}
		}
		drawQuad(tile, vertices, dir);
	}
}

void MapblockMeshGenerator::drawGlasslikeFramedNode()
{
	TileSpec tiles[6];
	for (int face = 0; face < 6; face++)
		getTile(g_6dirs[face], &tiles[face]);

	TileSpec glass_tiles[6];
	for (auto &glass_tile : glass_tiles)
		glass_tile = tiles[4];

	// Only respect H/V merge bits when paramtype2 = "glasslikeliquidlevel" (liquid tank)
	u8 param2 = (cur_node.f->param_type_2 == CPT2_GLASSLIKE_LIQUID_LEVEL) ?
			cur_node.n.getParam2() : 0;
	bool H_merge = !(param2 & 128);
	bool V_merge = !(param2 & 64);
	param2 &= 63;

	static const float a = BS / 2.0f;
	static const float g = a - 0.03f;
	static const float b = 0.876f * (BS / 2.0f);

	static const aabb3f frame_edges[FRAMED_EDGE_COUNT] = {
		aabb3f( b,  b, -a,  a,  a,  a), // y+
		aabb3f(-a,  b, -a, -b,  a,  a), // y+
		aabb3f( b, -a, -a,  a, -b,  a), // y-
		aabb3f(-a, -a, -a, -b, -b,  a), // y-
		aabb3f( b, -a,  b,  a,  a,  a), // x+
		aabb3f( b, -a, -a,  a,  a, -b), // x+
		aabb3f(-a, -a,  b, -b,  a,  a), // x-
		aabb3f(-a, -a, -a, -b,  a, -b), // x-
		aabb3f(-a,  b,  b,  a,  a,  a), // z+
		aabb3f(-a, -a,  b,  a, -b,  a), // z+
		aabb3f(-a, -a, -a,  a, -b, -b), // z-
		aabb3f(-a,  b, -a,  a,  a, -b), // z-
	};

	// tables of neighbor (connect if same type and merge allowed),
	// checked with g_26dirs

	// 1 = connect, 0 = face visible
	bool nb[FRAMED_NEIGHBOR_COUNT] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};

	// 1 = check
	static const bool check_nb_vertical [FRAMED_NEIGHBOR_COUNT] =
		{0,1,0,0,1,0, 0,0,0,0, 0,0,0,0, 0,0,0,0};
	static const bool check_nb_horizontal [FRAMED_NEIGHBOR_COUNT] =
		{1,0,1,1,0,1, 0,0,0,0, 1,1,1,1, 0,0,0,0};
	static const bool check_nb_all [FRAMED_NEIGHBOR_COUNT] =
		{1,1,1,1,1,1, 1,1,1,1, 1,1,1,1, 1,1,1,1};
	const bool *check_nb = check_nb_all;

	// neighbors checks for frames visibility
	if (H_merge || V_merge) {
		if (!H_merge)
			check_nb = check_nb_vertical; // vertical-only merge
		if (!V_merge)
			check_nb = check_nb_horizontal; // horizontal-only merge
		content_t current = cur_node.n.getContent();
		for (int i = 0; i < FRAMED_NEIGHBOR_COUNT; i++) {
			if (!check_nb[i])
				continue;
			v3s16 n2p = blockpos_nodes + cur_node.p + g_26dirs[i];
			MapNode n2 = data->m_vmanip.getNodeRefUnsafeCheckFlags(n2p);
			content_t n2c = n2.getContent();
			if (n2c == current)
				nb[i] = 1;
		}
	}

	// edge visibility

	static const u8 nb_triplet[FRAMED_EDGE_COUNT][3] = {
		{1, 2,  7}, {1, 5,  6}, {4, 2, 15}, {4, 5, 14},
		{2, 0, 11}, {2, 3, 13}, {5, 0, 10}, {5, 3, 12},
		{0, 1,  8}, {0, 4, 16}, {3, 4, 17}, {3, 1,  9},
	};

	for (int edge = 0; edge < FRAMED_EDGE_COUNT; edge++) {
		bool edge_invisible;
		if (nb[nb_triplet[edge][2]])
			edge_invisible = nb[nb_triplet[edge][0]] & nb[nb_triplet[edge][1]];
		else
			edge_invisible = nb[nb_triplet[edge][0]] ^ nb[nb_triplet[edge][1]];
		if (edge_invisible)
			continue;

		f32 txc[24];
		generateCuboidTextureCoords(frame_edges[edge], txc);
		drawAutoLightedCuboid(frame_edges[edge], tiles[1], txc);
	}

	for (int face = 0; face < 6; face++) {
		if (nb[face])
			continue;

		// Face at Z-
		v3f vertices[4] = {
			v3f(-a,  a, -g),
			v3f( a,  a, -g),
			v3f( a, -a, -g),
			v3f(-a, -a, -g),
		};

		for (v3f &vertex : vertices) {
			switch (face) {
				case D6D_ZP:
					vertex.rotateXZBy(180); break;
				case D6D_YP:
					vertex.rotateYZBy( 90); break;
				case D6D_XP:
					vertex.rotateXZBy( 90); break;
				case D6D_ZN:
					vertex.rotateXZBy(  0); break;
				case D6D_YN:
					vertex.rotateYZBy(-90); break;
				case D6D_XN:
					vertex.rotateXZBy(-90); break;
			}
		}
		v3s16 dir = g_6dirs[face];
		drawQuad(glass_tiles[face], vertices, dir);
	}

	// Optionally render internal liquid level defined by param2
	// Liquid is textured with 1 tile defined in nodedef 'special_tiles'
	auto &cf = *cur_node.f;
	if (param2 > 0 && cf.param_type_2 == CPT2_GLASSLIKE_LIQUID_LEVEL &&
			!cf.visuals->special_tiles[0].layers[0].empty()) {
		// Internal liquid level has param2 range 0 .. 63,
		// convert it to -0.5 .. 0.5
		float vlev = (param2 / 63.0f) * 2.0f - 1.0f;
		TileSpec tile;
		getSpecialTile(0, &tile);
		aabb3f box(
			-(nb[5] ? g : b),
			-(nb[4] ? g : b),
			-(nb[3] ? g : b),
			 (nb[2] ? g : b),
			 (nb[1] ? g : b) * vlev,
			 (nb[0] ? g : b)
		);
		f32 txc[24];
		generateCuboidTextureCoords(box, txc);
		drawAutoLightedCuboid(box, tile, txc);
	}
}

void MapblockMeshGenerator::drawTorchlikeNode()
{
	u8 wall = cur_node.n.getWallMounted(nodedef);
	u8 tileindex = 0;
	switch (wall) {
		case DWM_YP: tileindex = 1; break; // ceiling
		case DWM_YN: tileindex = 0; break; // floor
		case DWM_S1: tileindex = 1; break; // ceiling, but rotated
		case DWM_S2: tileindex = 0; break; // floor, but rotated
		default: tileindex = 2; // side (or invalid, shouldn't happen)
	}
	TileSpec tile;
	useTile(&tile, tileindex, 0, MATERIAL_FLAG_BACKFACE_CULLING);

	float size = BS / 2 * cur_node.f->visual_scale;
	v3f vertices[4] = {
		v3f(-size,  size, 0),
		v3f( size,  size, 0),
		v3f( size, -size, 0),
		v3f(-size, -size, 0),
	};

	for (v3f &vertex : vertices) {
		switch (wall) {
			case DWM_YP:
				vertex.Y += -size + BS/2;
				vertex.rotateXZBy(-45);
				break;
			case DWM_YN:
				vertex.Y += size - BS/2;
				vertex.rotateXZBy(45);
				break;
			case DWM_XP:
				vertex.X += -size + BS/2;
				break;
			case DWM_XN:
				vertex.X += -size + BS/2;
				vertex.rotateXZBy(180);
				break;
			case DWM_ZP:
				vertex.X += -size + BS/2;
				vertex.rotateXZBy(90);
				break;
			case DWM_ZN:
				vertex.X += -size + BS/2;
				vertex.rotateXZBy(-90);
				break;
			case DWM_S1:
				// same as DWM_YP, but rotated 90°
				vertex.Y += -size + BS/2;
				vertex.rotateXZBy(45);
				break;
			case DWM_S2:
				// same as DWM_YN, but rotated -90°
				vertex.Y += size - BS/2;
				vertex.rotateXZBy(-45);
				break;
		}
	}
	drawQuad(tile, vertices);
}

void MapblockMeshGenerator::drawSignlikeNode()
{
	u8 wall = cur_node.n.getWallMounted(nodedef);
	TileSpec tile;
	useTile(&tile, 0, 0, MATERIAL_FLAG_BACKFACE_CULLING);
	static const float offset = BS / 16;
	float size = BS / 2 * cur_node.f->visual_scale;
	// Wall at X+ of node
	v3f vertices[4] = {
		v3f(BS / 2 - offset,  size,  size),
		v3f(BS / 2 - offset,  size, -size),
		v3f(BS / 2 - offset, -size, -size),
		v3f(BS / 2 - offset, -size,  size),
	};

	for (v3f &vertex : vertices) {
		switch (wall) {
			case DWM_YP:
				vertex.rotateXYBy( 90); break;
			case DWM_YN:
				vertex.rotateXYBy(-90); break;
			case DWM_XP:
				vertex.rotateXZBy(  0); break;
			case DWM_XN:
				vertex.rotateXZBy(180); break;
			case DWM_ZP:
				vertex.rotateXZBy( 90); break;
			case DWM_ZN:
				vertex.rotateXZBy(-90); break;
			case DWM_S1:
				vertex.rotateXYBy( 90); vertex.rotateXZBy(90); break;
			case DWM_S2:
				vertex.rotateXYBy(-90); vertex.rotateXZBy(-90); break;
		}
	}
	drawQuad(tile, vertices);
}

void MapblockMeshGenerator::drawPlantlikeQuad(const TileSpec &tile,
		float rotation, float quad_offset, bool offset_top_only)
{
	const f32 scale = cur_plant.scale;
	v3f vertices[4] = {
		v3f(-scale, -BS / 2 + 2.0 * scale * cur_plant.plant_height, 0),
		v3f( scale, -BS / 2 + 2.0 * scale * cur_plant.plant_height, 0),
		v3f( scale, -BS / 2, 0),
		v3f(-scale, -BS / 2, 0),
	};
	if (cur_plant.random_offset_Y) {
		PseudoRandom yrng(cur_plant.face_num++
				| cur_node.p.X << 16
				| cur_node.p.Z << 8
				| cur_node.p.Y << 24);
		cur_plant.offset.Y = -BS * ((yrng.next() % 16 / 16.0) * 0.125);
	}
	int offset_count = offset_top_only ? 2 : 4;
	for (int i = 0; i < offset_count; i++)
		vertices[i].Z += quad_offset;

	for (v3f &vertex : vertices) {
		vertex.rotateXZBy(rotation + cur_plant.rotate_degree);
		vertex += cur_plant.offset;
	}

	u8 wall = cur_node.n.getWallMounted(nodedef);
	if (wall != DWM_YN) {
		for (v3f &vertex : vertices) {
			switch (wall) {
				case DWM_YP:
					vertex.rotateYZBy(180);
					vertex.rotateXZBy(180);
					break;
				case DWM_XP:
					vertex.rotateXYBy(90);
					break;
				case DWM_XN:
					vertex.rotateXYBy(-90);
					vertex.rotateYZBy(180);
					break;
				case DWM_ZP:
					vertex.rotateYZBy(-90);
					vertex.rotateXYBy(90);
					break;
				case DWM_ZN:
					vertex.rotateYZBy(90);
					vertex.rotateXYBy(90);
					break;
			}
		}
	}

	drawQuad(tile, vertices, v3s16(0, 0, 0), cur_plant.plant_height);
}

void MapblockMeshGenerator::drawPlantlike(const TileSpec &tile, bool is_rooted)
{
	cur_plant.draw_style = PLANT_STYLE_CROSS;
	cur_plant.offset = v3f(0, 0, 0);
	cur_plant.scale = BS / 2 * cur_node.f->visual_scale;
	cur_plant.rotate_degree = 0.0f;
	cur_plant.random_offset_Y = false;
	cur_plant.face_num = 0;
	cur_plant.plant_height = 1.0;

	switch (cur_node.f->param_type_2) {
	case CPT2_MESHOPTIONS:
		cur_plant.draw_style = PlantlikeStyle(cur_node.n.param2 & MO_MASK_STYLE);
		if (cur_node.n.param2 & MO_BIT_SCALE_SQRT2)
			cur_plant.scale *= 1.41421;
		if (cur_node.n.param2 & MO_BIT_RANDOM_OFFSET) {
			PseudoRandom rng(cur_node.p.X << 8 | cur_node.p.Z | cur_node.p.Y << 16);
			cur_plant.offset.X = BS * ((rng.next() % 16 / 16.0) * 0.29 - 0.145);
			cur_plant.offset.Z = BS * ((rng.next() % 16 / 16.0) * 0.29 - 0.145);
		}
		if (cur_node.n.param2 & MO_BIT_RANDOM_OFFSET_Y)
			cur_plant.random_offset_Y = true;
		break;

	case CPT2_DEGROTATE:
	case CPT2_COLORED_DEGROTATE:
		cur_plant.rotate_degree = 1.5f * cur_node.n.getDegRotate(nodedef);
		break;

	case CPT2_LEVELED:
		cur_plant.plant_height = cur_node.n.param2 / 16.0;
		break;

	default:
		break;
	}

	if (is_rooted) {
		u8 wall = cur_node.n.getWallMounted(nodedef);
		switch (wall) {
			case DWM_YP:
				cur_plant.offset.Y += BS*2;
				break;
			case DWM_XN:
			case DWM_XP:
			case DWM_ZN:
			case DWM_ZP:
				cur_plant.offset.X += -BS;
				cur_plant.offset.Y +=  BS;
				break;
		}
	}

	// Terraverse: a plant block in its cell of the quarter grid, as wide as it and as tall, crossed square to the grid so
	// it never leaves it (plant_cell, 2026-12-22)
	if (const std::optional<plant_cell::Cell> c = plant_cell::ofBlock(*cur_node.f, cur_node.p)) {
		if (m_herbs) {
			const v3s16 stand = blockpos_nodes + cur_node.p;
			// (its cell rolled where it stands, as it's pointed at: plant_cell::ofBlock of its absolute place)
			const plant_cell::Cell at = plant_cell::of(stand, c->size);
			m_herbs->push_back(sward::Herb{ .stand = stand, .x = at.u + at.size / 2, .z = at.v + at.size / 2,
				.lift = 0, .half = at.size * 0.70710678f, .tall = at.size,
				// (turned and leant by where it is, as the grid's are: spots::of)
				.turn = (float)(((u32)stand.X * 73856093u ^ (u32)stand.Y * 83492791u ^ (u32)stand.Z * 19349663u) * 2654435761u >> 23) * 360 / 512,
				.tilt = 0.08f, .content = cur_node.n.getContent() });
			return;
		}
		cur_plant.scale = BS / 2 * c->size * 1.41421356f; // (corner to corner, filling its cell)
		cur_plant.plant_height = 0.70710678f; // (and as tall as its cell's across, not its diagonal)
		cur_plant.offset = v3f((c->u + c->size / 2 - 0.5f) * BS, cur_plant.offset.Y, (c->v + c->size / 2 - 0.5f) * BS);
		cur_plant.rotate_degree = 0;
		cur_plant.random_offset_Y = false;
		drawPlantlikeQuad(tile, 45);
		drawPlantlikeQuad(tile, -45);
		return;
	}

	switch (cur_plant.draw_style) {
	case PLANT_STYLE_CROSS:
		drawPlantlikeQuad(tile, 46);
		drawPlantlikeQuad(tile, -44);
		break;

	case PLANT_STYLE_CROSS2:
		drawPlantlikeQuad(tile, 91);
		drawPlantlikeQuad(tile, 1);
		break;

	case PLANT_STYLE_STAR:
		drawPlantlikeQuad(tile, 121);
		drawPlantlikeQuad(tile, 241);
		drawPlantlikeQuad(tile, 1);
		break;

	case PLANT_STYLE_HASH:
		drawPlantlikeQuad(tile,   1, BS / 4);
		drawPlantlikeQuad(tile,  91, BS / 4);
		drawPlantlikeQuad(tile, 181, BS / 4);
		drawPlantlikeQuad(tile, 271, BS / 4);
		break;

	case PLANT_STYLE_HASH2:
		drawPlantlikeQuad(tile,   1, -BS / 2, true);
		drawPlantlikeQuad(tile,  91, -BS / 2, true);
		drawPlantlikeQuad(tile, 181, -BS / 2, true);
		drawPlantlikeQuad(tile, 271, -BS / 2, true);
		break;
	}
}

void MapblockMeshGenerator::drawPlantlikeNode()
{
	TileSpec tile;
	useTile(&tile);
	drawPlantlike(tile);
}

void MapblockMeshGenerator::drawPlantlikeRootedNode()
{
	drawSolidNode<false>();

	TileSpec tile;
	useTile(&tile, 0, 0, 0, true);
	cur_node.origin += v3f(0, BS, 0);
	cur_node.p.Y++;
	if (data->m_smooth_lighting) {
		getSmoothLightFrame();
	} else {
		MapNode ntop = data->m_vmanip.getNodeRefUnsafeCheckFlags(blockpos_nodes + cur_node.p);
		auto light = LightPair(getInteriorLight(ntop, 0, nodedef));
		cur_node.lcolor = encode_light(light, cur_node.f->light_source);
	}
	drawPlantlike(tile, true);
	cur_node.p.Y--;
}

void MapblockMeshGenerator::drawFirelikeQuad(const TileSpec &tile, float rotation,
		float opening_angle, float offset_h, float offset_v)
{
	const f32 scale = BS / 2 * cur_node.f->visual_scale;
	v3f vertices[4] = {
		v3f(-scale, -BS / 2 + scale * 2, 0),
		v3f( scale, -BS / 2 + scale * 2, 0),
		v3f( scale, -BS / 2, 0),
		v3f(-scale, -BS / 2, 0),
	};

	for (v3f &vertex : vertices) {
		vertex.rotateYZBy(opening_angle);
		vertex.Z += offset_h;
		vertex.rotateXZBy(rotation);
		vertex.Y += offset_v;
	}
	drawQuad(tile, vertices);
}

void MapblockMeshGenerator::drawFirelikeNode()
{
	TileSpec tile;
	useTile(&tile);

	// Check for adjacent nodes
	bool neighbors = false;
	bool neighbor[6] = {0, 0, 0, 0, 0, 0};
	content_t current = cur_node.n.getContent();
	for (int i = 0; i < 6; i++) {
		v3s16 n2p = blockpos_nodes + cur_node.p + g_6dirs[i];
		MapNode n2 = data->m_vmanip.getNodeRefUnsafeCheckFlags(n2p);
		content_t n2c = n2.getContent();
		if (n2c != CONTENT_IGNORE && n2c != CONTENT_AIR && n2c != current) {
			neighbor[i] = true;
			neighbors = true;
		}
	}
	bool drawBasicFire = neighbor[D6D_YN] || !neighbors;
	bool drawBottomFire = neighbor[D6D_YP];

	if (drawBasicFire || neighbor[D6D_ZP])
		drawFirelikeQuad(tile, 0, -10, 0.4 * BS);
	else if (drawBottomFire)
		drawFirelikeQuad(tile, 0, 70, 0.47 * BS, 0.484 * BS);

	if (drawBasicFire || neighbor[D6D_XN])
		drawFirelikeQuad(tile, 90, -10, 0.4 * BS);
	else if (drawBottomFire)
		drawFirelikeQuad(tile, 90, 70, 0.47 * BS, 0.484 * BS);

	if (drawBasicFire || neighbor[D6D_ZN])
		drawFirelikeQuad(tile, 180, -10, 0.4 * BS);
	else if (drawBottomFire)
		drawFirelikeQuad(tile, 180, 70, 0.47 * BS, 0.484 * BS);

	if (drawBasicFire || neighbor[D6D_XP])
		drawFirelikeQuad(tile, 270, -10, 0.4 * BS);
	else if (drawBottomFire)
		drawFirelikeQuad(tile, 270, 70, 0.47 * BS, 0.484 * BS);

	if (drawBasicFire) {
		drawFirelikeQuad(tile, 45, 0, 0.0);
		drawFirelikeQuad(tile, -45, 0, 0.0);
	}
}

void MapblockMeshGenerator::drawFencelikeNode()
{
	TileSpec tile_nocrack;
	useTile(&tile_nocrack, 0, 0, MATERIAL_FLAG_CRACK);

	// Put wood the right way around in the posts
	TileSpec tile_rot = tile_nocrack;
	tile_rot.rotation = TileRotation::R90;

	static const f32 post_rad = BS / 8;
	static const f32 bar_rad  = BS / 16;
	static const f32 bar_len  = BS / 2 - post_rad;

	// The post - always present
	static const aabb3f post(-post_rad, -BS / 2, -post_rad,
	                          post_rad,  BS / 2,  post_rad);
	static const f32 postuv[24] = {
		0.375, 0.375, 0.625, 0.625,
		0.375, 0.375, 0.625, 0.625,
		0.000, 0.000, 0.250, 1.000,
		0.250, 0.000, 0.500, 1.000,
		0.500, 0.000, 0.750, 1.000,
		0.750, 0.000, 1.000, 1.000,
	};
	drawAutoLightedCuboid(post, tile_rot, postuv);

	// Now a section of fence, +X, if there's a post there
	v3s16 p2 = cur_node.p;
	p2.X++;
	MapNode n2 = data->m_vmanip.getNodeRefUnsafeCheckFlags(blockpos_nodes + p2);
	const ContentFeatures *f2 = &nodedef->get(n2);
	if (f2->drawtype == NDT_FENCELIKE) {
		static const aabb3f bar_x1(BS / 2 - bar_len,  BS / 4 - bar_rad, -bar_rad,
		                           BS / 2 + bar_len,  BS / 4 + bar_rad,  bar_rad);
		static const aabb3f bar_x2(BS / 2 - bar_len, -BS / 4 - bar_rad, -bar_rad,
		                           BS / 2 + bar_len, -BS / 4 + bar_rad,  bar_rad);
		static const f32 xrailuv[24] = {
			0.000, 0.125, 1.000, 0.250,
			0.000, 0.250, 1.000, 0.375,
			0.375, 0.375, 0.500, 0.500,
			0.625, 0.625, 0.750, 0.750,
			0.000, 0.500, 1.000, 0.625,
			0.000, 0.875, 1.000, 1.000,
		};
		drawAutoLightedCuboid(bar_x1, tile_nocrack, xrailuv);
		drawAutoLightedCuboid(bar_x2, tile_nocrack, xrailuv);
	}

	// Now a section of fence, +Z, if there's a post there
	p2 = cur_node.p;
	p2.Z++;
	n2 = data->m_vmanip.getNodeRefUnsafeCheckFlags(blockpos_nodes + p2);
	f2 = &nodedef->get(n2);
	if (f2->drawtype == NDT_FENCELIKE) {
		static const aabb3f bar_z1(-bar_rad,  BS / 4 - bar_rad, BS / 2 - bar_len,
		                            bar_rad,  BS / 4 + bar_rad, BS / 2 + bar_len);
		static const aabb3f bar_z2(-bar_rad, -BS / 4 - bar_rad, BS / 2 - bar_len,
		                            bar_rad, -BS / 4 + bar_rad, BS / 2 + bar_len);
		static const f32 zrailuv[24] = {
			0.1875, 0.0625, 0.3125, 0.3125, // cannot rotate; stretch
			0.2500, 0.0625, 0.3750, 0.3125, // for wood texture instead
			0.0000, 0.5625, 1.0000, 0.6875,
			0.0000, 0.3750, 1.0000, 0.5000,
			0.3750, 0.3750, 0.5000, 0.5000,
			0.6250, 0.6250, 0.7500, 0.7500,
		};
		drawAutoLightedCuboid(bar_z1, tile_nocrack, zrailuv);
		drawAutoLightedCuboid(bar_z2, tile_nocrack, zrailuv);
	}
}

bool MapblockMeshGenerator::isSameRail(v3s16 dir)
{
	MapNode node2 = data->m_vmanip.getNodeRefUnsafeCheckFlags(
			blockpos_nodes + cur_node.p + dir);
	if (node2.getContent() == cur_node.n.getContent())
		return true;
	const ContentFeatures &def2 = nodedef->get(node2);
	return ((def2.drawtype == NDT_RAILLIKE) &&
		(def2.getGroup(raillike_groupname) == cur_rail.raillike_group));
}

namespace {
	static const v3s16 rail_direction[4] = {
		v3s16( 0, 0,  1),
		v3s16( 0, 0, -1),
		v3s16(-1, 0,  0),
		v3s16( 1, 0,  0),
	};
	static const int rail_slope_angle[4] = {0, 180, 90, -90};

	enum RailTile {
		straight,
		curved,
		junction,
		cross,
	};
	struct RailDesc {
		int tile_index;
		int angle;
	};
	static const RailDesc rail_kinds[16] = {
		                 // +x -x -z +z
		                 //-------------
		{straight,   0}, //  .  .  .  .
		{straight,   0}, //  .  .  . +Z
		{straight,   0}, //  .  . -Z  .
		{straight,   0}, //  .  . -Z +Z
		{straight,  90}, //  . -X  .  .
		{  curved, 180}, //  . -X  . +Z
		{  curved, 270}, //  . -X -Z  .
		{junction, 180}, //  . -X -Z +Z
		{straight,  90}, // +X  .  .  .
		{  curved,  90}, // +X  .  . +Z
		{  curved,   0}, // +X  . -Z  .
		{junction,   0}, // +X  . -Z +Z
		{straight,  90}, // +X -X  .  .
		{junction,  90}, // +X -X  . +Z
		{junction, 270}, // +X -X -Z  .
		{   cross,   0}, // +X -X -Z +Z
	};
}

void MapblockMeshGenerator::drawRaillikeNode()
{
	cur_rail.raillike_group = cur_node.f->getGroup(raillike_groupname);

	int code = 0;
	int angle;
	int tile_index;
	bool sloped = false;
	for (int dir = 0; dir < 4; dir++) {
		bool rail_above = isSameRail(rail_direction[dir] + v3s16(0, 1, 0));
		if (rail_above) {
			sloped = true;
			angle = rail_slope_angle[dir];
		}
		if (rail_above ||
				isSameRail(rail_direction[dir]) ||
				isSameRail(rail_direction[dir] + v3s16(0, -1, 0)))
			code |= 1 << dir;
	}

	if (sloped) {
		tile_index = straight;
	} else {
		tile_index = rail_kinds[code].tile_index;
		angle = rail_kinds[code].angle;
	}

	TileSpec tile;
	useTile(&tile, tile_index, 0, MATERIAL_FLAG_BACKFACE_CULLING);

	static const float offset = BS / 64;
	static const float size   = BS / 2;
	float y2 = sloped ? size : -size;
	v3f vertices[4] = {
		v3f(-size,    y2 + offset,  size),
		v3f( size,    y2 + offset,  size),
		v3f( size, -size + offset, -size),
		v3f(-size, -size + offset, -size),
	};
	if (angle)
		for (v3f &vertex : vertices)
			vertex.rotateXZBy(angle);
	drawQuad(tile, vertices);
}

void MapblockMeshGenerator::drawAllfacesNode()
{
	static const aabb3f box(-BS / 2, -BS / 2, -BS / 2, BS / 2, BS / 2, BS / 2);
	TileSpec tiles[6];
	for (int face = 0; face < 6; face++)
		getTile(tile_dirs[face], &tiles[face]);
#if USE_SHELL
	// Terraverse: a canopy is thousands of leaves, and drawing every face
	// between two of them made trees most of the vertices on screen. Only
	// faces onto something see-through are drawn; a log hides one too. Ground
	// may be cut or smoothed, so it never hides a face.
	u8 mask = 0;
	for (int face = 0; face < 6; face++) {
		const ContentFeatures &f2 = nodedef->get(data->m_vmanip.getNodeRefUnsafeCheckFlags(
				blockpos_nodes + cur_node.p + tile_dirs[face]));
		if (f2.drawtype == NDT_ALLFACES || f2.drawtype == NDT_ALLFACES_OPTIONAL ||
				(f2.drawtype == NDT_NORMAL && !f2.is_ground_content))
			mask |= 1 << face;
	}
	drawAutoLightedCuboid(box, tiles, 6, nullptr, mask);
#else
	drawAutoLightedCuboid(box, tiles, 6);
#endif
}

void MapblockMeshGenerator::drawNodeboxNode()
{
	TileSpec tiles[6];
	for (int face = 0; face < 6; face++) {
		// Handles facedir rotation for textures
		getTile(tile_dirs[face], &tiles[face]);
	}

	bool param2_is_rotation =
			cur_node.f->param_type_2 == CPT2_COLORED_FACEDIR ||
			cur_node.f->param_type_2 == CPT2_COLORED_WALLMOUNTED ||
			cur_node.f->param_type_2 == CPT2_COLORED_4DIR ||
			cur_node.f->param_type_2 == CPT2_FACEDIR ||
			cur_node.f->param_type_2 == CPT2_WALLMOUNTED ||
			cur_node.f->param_type_2 == CPT2_4DIR;

	bool param2_is_level =
			cur_node.f->param_type_2 == CPT2_LEVELED;

	// locate possible neighboring nodes to connect to
	u8 neighbors_set = 0;
	u8 solid_neighbors = 0;
	u8 sametype_neighbors = 0;
	for (int dir = 0; dir != 6; dir++) {
		u8 flag = 1 << dir;
		v3s16 p2 = blockpos_nodes + cur_node.p + tile_dirs[dir];
		MapNode n2 = data->m_vmanip.getNodeRefUnsafeCheckFlags(p2);

		// mark neighbors that are the same node type
		// and have the same rotation or higher level stored as param2
		if (n2.param0 == cur_node.n.param0 &&
				(!param2_is_rotation || cur_node.n.param2 == n2.param2) &&
				(!param2_is_level || cur_node.n.param2 <= n2.param2))
			sametype_neighbors |= flag;

		// mark neighbors that are simple solid blocks
		if (nodedef->get(n2).drawtype == NDT_NORMAL)
			solid_neighbors |= flag;

		if (cur_node.f->node_box.type == NODEBOX_CONNECTED) {
			p2 = blockpos_nodes + cur_node.p + nodebox_connection_dirs[dir];
			n2 = data->m_vmanip.getNodeRefUnsafeCheckFlags(p2);
			if (nodedef->nodeboxConnects(cur_node.n, n2, flag))
				neighbors_set |= flag;
		}
	}

	std::vector<aabb3f> boxes;
	cur_node.n.getNodeBoxes(nodedef, &boxes, neighbors_set);

	std::vector<u8> masks;
	masks.reserve(boxes.size());
	for (const auto &box : boxes)
		masks.push_back(getNodeBoxMask(box, solid_neighbors, sametype_neighbors));

	bool is_transparent = false;
	for (const TileSpec &tile : tiles) {
		if (tile.layers[0].isTransparent()) {
			is_transparent = true;
			break;
		}
	}

	// If "blend"-mode transparent, split boxes, so transparency sorting can work
	// properly.
	if (is_transparent) {
		std::vector<float> sections;
		// There will be 8 default splits + Min&Max for each nodebox
		sections.reserve(8 + 2 * boxes.size());

		// Default split at node bounds, up to 3 nodes in each direction
		for (int half_node = -7; half_node < 8; half_node += 2)
			sections.push_back(half_node * 0.5f * BS);
		assert(sections.size() == 8);

		for (int axis = 0; axis < 3; axis++) {
			// Faces that would appear between split boxes will be masked away
			// using these masks, they hate this simple trick.
			// mask_neg / _pos for the box side that goes in negative / positive
			// `axis` direction respectively.
			int mask_axis = std::array<int, 3>{1, 0, 2}[axis];
			u8 mask_pos = 1 << (mask_axis * 2);
			u8 mask_neg = 1 << (mask_axis * 2 + 1);

			// identify sections

			// Start with the 8 default splits
			sections.resize(8);

			// Add edges of existing node boxes
			for (size_t i = 0; i < boxes.size(); i++) {
				sections.push_back(boxes[i].MinEdge[axis]);
				sections.push_back(boxes[i].MaxEdge[axis]);
			}

			// split the boxes at recorded sections

			// limit splits to avoid runaway crash if inner loop adds infinite splits
			// due to e.g. precision problems.
			// 100 is just an arbitrary, reasonably high number.
			for (size_t i = 0; i < boxes.size() && i < 100; i++) {
				aabb3f *box = &boxes[i];
				for (float section : sections) {
					if (box->MinEdge[axis] < section - 1.0e-3f
							&& box->MaxEdge[axis] > section + 1.0e-3f) {
						aabb3f copy(*box);
						copy.MinEdge[axis] = section;
						box->MaxEdge[axis] = section;
						boxes.push_back(copy);
						masks.push_back(masks[i] | mask_neg);
						masks[i] |= mask_pos;
						box = &boxes[i]; // find new address of the box in case of reallocation
					}
				}
			}
		}
	}
	assert(masks.size() == boxes.size());

	for (size_t i = 0; i < boxes.size(); ++i) {
		const auto &box = boxes[i];
		u8 mask = masks[i];

		f32 txc[24];
		generateCuboidTextureCoords(box, txc);
		drawAutoLightedCuboid(box, tiles, 6, txc, mask);
	}
}

void MapblockMeshGenerator::drawMeshNode()
{
	u8 facedir = 0;
	scene::IMesh* mesh;
	int degrotate = 0;

	if (cur_node.f->param_type_2 == CPT2_FACEDIR ||
			cur_node.f->param_type_2 == CPT2_COLORED_FACEDIR ||
			cur_node.f->param_type_2 == CPT2_4DIR ||
			cur_node.f->param_type_2 == CPT2_COLORED_4DIR) {
		facedir = cur_node.n.getFaceDir(nodedef);
	} else if (cur_node.f->param_type_2 == CPT2_WALLMOUNTED ||
			cur_node.f->param_type_2 == CPT2_COLORED_WALLMOUNTED) {
		// Convert wallmounted to 6dfacedir.
		facedir = cur_node.n.getWallMounted(nodedef);
		facedir = wallmounted_to_facedir[facedir];
	} else if (cur_node.f->param_type_2 == CPT2_DEGROTATE ||
			cur_node.f->param_type_2 == CPT2_COLORED_DEGROTATE) {
		degrotate = cur_node.n.getDegRotate(nodedef);
	}

	auto *mesh_ptr = cur_node.f->visuals->mesh_ptr;
	if (mesh_ptr) {
		// clone and rotate mesh
		mesh = cloneStaticMesh(mesh_ptr);
		bool modified = true;
		if (facedir)
			rotateMeshBy6dFacedir(mesh, facedir);
		else if (degrotate)
			rotateMeshXZby(mesh, 1.5f * degrotate);
		else
			modified = false;
		if (modified) {
			recalculateBoundingBox(mesh);
		}
	} else {
		warningstream << "drawMeshNode(): missing mesh" << std::endl;
		return;
	}

	// Terraverse: sunk onto cut ground under it (sprint 202, sunk.h)
	const v3f origin = cur_node.origin - v3f(0, sunk::depth(*cur_node.f, cur_node.n.param2) * BS / 16, 0);
	for (u32 j = 0; j < mesh->getMeshBufferCount(); j++) {
		// Only up to 6 tiles are supported
		const u32 tile_idx = mesh->getTextureSlot(j);
		TileSpec tile;
		useTile(&tile, MYMIN(tile_idx, 5));

		scene::IMeshBuffer *buf = mesh->getMeshBuffer(j);
		video::S3DVertex *vertices = (video::S3DVertex *)buf->getVertices();
		u32 vertex_count = buf->getVertexCount();

		// Mesh is always private here. So the lighting is applied to each
		// vertex right here.
		if (data->m_smooth_lighting) {
			for (u32 k = 0; k < vertex_count; k++) {
				video::S3DVertex &vertex = vertices[k];
				vertex.Color = blendLightColor(vertex.Pos, vertex.Normal);
				vertex.Pos += origin;
			}
		} else {
			for (u32 k = 0; k < vertex_count; k++) {
				video::S3DVertex &vertex = vertices[k];
				vertex.Color = cur_node.lcolor;
				vertex.Pos += origin;
			}
		}
		collector->append(tile, vertices, vertex_count,
			buf->getIndices(), buf->getIndexCount());
	}
	mesh->drop();
}

// also called when the drawtype is known but should have been pre-converted
void MapblockMeshGenerator::errorUnknownDrawtype()
{
	infostream << "Got drawtype " << cur_node.f->drawtype << std::endl;
	FATAL_ERROR("Unknown drawtype");
}

void MapblockMeshGenerator::drawSpots()
{
	if (!data->m_crops || data->m_plots.empty())
		return;
	const s32 side = data->m_side_length;
	content_t tilled_id;
	const std::optional<content_t> tilled = nodedef->getId("core:tilled", tilled_id) ? std::optional(tilled_id) : std::nullopt;
	for (const spots::Sprite &s : spots::of(data->m_plots, *data->m_crops, data->m_now, tilled)) {
		// drawn by the mesh its stand (the node over its ground) is in, unless something solid stands there
		const v3s16 stand = s.ground + v3s16(0, 1, 0), rel = stand - blockpos_nodes;
		if (rel.X < 0 || rel.Y < 0 || rel.Z < 0 || rel.X >= side || rel.Y >= side || rel.Z >= side)
			continue;
		const MapNode there = data->m_vmanip.getNodeRefUnsafeCheckFlags(stand);
		const ContentFeatures &f = nodedef->get(there);
		if (f.walkable || f.drawtype == NDT_LIQUID || f.drawtype == NDT_FLOWINGLIQUID)
			continue;
		cur_node.p = rel;
		cur_node.n = MapNode(s.content, there.param1, 0);
		cur_node.f = &nodedef->get(s.content);
		const ground::Top *top = groundTop(s.ground);
		const float lift = top ? top->height(s.x, s.z) - 1 : 0;
		// (a crop handed over as a herb: two crossed quads standing, as spots::of makes them; its soil, flat, drawn here)
		if (m_herbs && s.quads.size() == 2 && s.quads[0][0].Y > s.quads[0][3].Y) {
			const v3f across = s.quads[0][1] - s.quads[0][0];
			m_herbs->push_back(sward::Herb{ .stand = stand, .x = s.x, .z = s.z, .lift = lift,
				.half = across.getLength() / 2 / BS, .tall = (s.quads[0][0].Y - s.quads[0][3].Y) / BS,
				.turn = (float)(std::atan2(across.Z, across.X) * core::RADTODEG) - 45 /* (rotateXZBy's sense) */, .tilt = s.tilt, .content = s.content });
			continue;
		}
		cur_node.origin = intToFloat(rel, BS) + v3f((s.x - 0.5f) * BS, (lift - 0.5f) * BS, (s.z - 0.5f) * BS);
		if (data->m_smooth_lighting)
			getSmoothLightFrame();
		else
			cur_node.lcolor = encode_light(LightPair(getInteriorLight(cur_node.n, 0, nodedef)), 0);
		TileSpec tile;
		useTile(&tile);
		for (const std::array<v3f, 4> &q : s.quads) {
			v3f corners[4] = { q[0], q[1], q[2], q[3] };
			drawQuad(tile, corners, v3s16(0, 0, 0), 1);
		}
	}
}

void MapblockMeshGenerator::drawNode()
{
	if (cur_node.f->drawtype == NDT_AIRLIKE)
		return; // Not drawn at all

	cur_node.origin = intToFloat(cur_node.p, BS);
	// Solid nodes don't need the usual setup
	if (cur_node.f->drawtype == NDT_NORMAL) {
		if (const shape::Shape *cut = cutShape(blockpos_nodes + cur_node.p)) {
			m_used_detail = true;
			drawShape(coarse(*cut, data->m_detail));
		} else
			drawSolidNode<false>();
		drawCutFace();
		return;
	}
	// Terraverse: glass cut to a shape (a pane, a lens laid by a scene: sprint 197) is drawn as a cut solid node is,
	// its faces glass's own (a pane's two broad faces, its edges); whole, it's drawn as glass
	if (cur_node.f->drawtype == NDT_GLASSLIKE) {
		if (const shape::Shape *cut = cutShape(blockpos_nodes + cur_node.p)) {
			m_used_detail = true;
			drawShape(coarse(*cut, data->m_detail));
			return;
		}
	}
	if (cur_node.f->drawtype == NDT_LIQUID) {
		// Terraverse: the liquid layer draws it (sprint 82: the sea meets the shore's fills)
		if (itemgroup_get(cur_node.f->groups, "liquid_layer"))
			return;
		drawSolidNode<true>();
		drawCutFace();
		return;
	}

	// Terraverse: what stands on smoothed ground (a plant) stands on its surface
	if (!cur_node.f->walkable && cur_node.f->drawtype != NDT_FLOWINGLIQUID) {
		const v3s16 below = blockpos_nodes + cur_node.p - v3s16(0, 1, 0);
		if (const ground::Top *top = groundTop(below))
			cur_node.origin.Y += (top->height(0.5f, 0.5f) - 1) * BS;
	}

	if (data->m_smooth_lighting) {
		getSmoothLightFrame();
	} else {
		auto light = LightPair(getInteriorLight(cur_node.n, 0, nodedef));
		cur_node.lcolor = encode_light(light, cur_node.f->light_source);
	}
	switch (cur_node.f->drawtype) {
		case NDT_FLOWINGLIQUID:     drawLiquidNode(); break;
		case NDT_GLASSLIKE:         drawGlasslikeNode(); drawCutFace(); break;
		case NDT_GLASSLIKE_FRAMED:  drawGlasslikeFramedNode(); drawCutFace(); break;
		case NDT_ALLFACES:          drawAllfacesNode(); drawCutFace(); break;
		case NDT_TORCHLIKE:         drawTorchlikeNode(); break;
		case NDT_SIGNLIKE:          drawSignlikeNode(); break;
		case NDT_PLANTLIKE:         drawPlantlikeNode(); break;
		case NDT_PLANTLIKE_ROOTED:  drawPlantlikeRootedNode(); break;
		case NDT_FIRELIKE:          drawFirelikeNode(); break;
		case NDT_FENCELIKE:         drawFencelikeNode(); break;
		case NDT_RAILLIKE:          drawRaillikeNode(); break;
		case NDT_NODEBOX:           drawNodeboxNode(); break;
		case NDT_MESH:              drawMeshNode(); break;
		default:                    errorUnknownDrawtype(); break;
	}
}

// Terraverse: the shape the ground at p takes, if it's smoothed. A cut
// cell (the atlas's) keeps its cube (its cut faces are drawn for it), and
// the ground beside it is shaped against a cube.
const ground::Top *MapblockMeshGenerator::groundTop(v3s16 p) const
{
	// (by the area's index where it's in it: a hash lookup a call was most of this; the map's nodes never move, so
	// what's handed out stays put)
	const VoxelArea &area = data->m_vmanip.m_area;
	const bool indexed = area.contains(p);
	if (indexed) {
		if (m_top_at.empty())
			m_top_at.assign((size_t)area.getVolume(), nullptr);
		if (const std::optional<ground::Top> *known = m_top_at[(size_t)area.index(p)])
			return *known ? &**known : nullptr;
	}
	auto it = m_tops.find(p);
	if (it == m_tops.end())
		it = m_tops.emplace(p, findGroundTop(p)).first;
	if (indexed)
		m_top_at[(size_t)area.index(p)] = &it->second;
	return it->second ? &*it->second : nullptr;
}

std::optional<ground::Top> MapblockMeshGenerator::findGroundTop(v3s16 p) const
{
	// cut, or under a cut node (what rose from it, kept): as it's cut
	if (cutShape(p) || cutShape(p + v3s16(0, 1, 0)))
		return std::nullopt;
	const auto get = [&](v3s16 q) { return ground::seen(data->m_vmanip.getNodeNoExNoEmerge(q), cutShape(q)); };
	const auto cut = [&](v3s16 q) { return data->m_atlas && data->m_cuts.count(q) > 0; };
	const auto rise = [&](v3s16 q) {
		const auto it = data->m_rises.find(q);
		return it == data->m_rises.end() ? std::optional<int>() : std::optional<int>(it->second);
	};
	const auto memo = [&](v3s16 q, const auto &work) {
		const auto known = m_surfaces.find(q);
		return known != m_surfaces.end() ? known->second : m_surfaces.emplace(q, work()).first->second;
	};
	const auto columns = [&](s16 x, s16 z, int near, const auto &work) {
		const u64 key = (u64)(u16)x | ((u64)(u16)z << 16) | ((u64)(u32)near << 32);
		const auto known = m_columns.find(key);
		return known != m_columns.end() ? known->second : m_columns.emplace(key, work()).first->second;
	};
	return ground::Ground(*nodedef).top(get, cut, rise, p, memo, columns);
}

/*
	Terraverse: smoothed ground (ground::Top), in voxels of a sixteenth: each
	row of columns' tops, a quad a run of one height; a riser where two
	columns side by side stand differently, from the lower to the higher;
	at the block's sides, a wall from where the neighbour stands no lower
	than (Top::beside) up to each column, where it's higher. Its bottom is
	the cube's. Textured as the cube's faces: a top as the cube's top; a
	riser from its own top edge down, as a cube's side from its top, so
	each step shows the side's top (grass on a grass block).
*/
video::SColor MapblockMeshGenerator::groundLight(v3s16 p, int below) const
{
	// (as drawGround's flat light: the air over it, past any cut node there, and over its column's top)
	v3s16 over = p + v3s16(0, 1 + below, 0);
	while (cutShape(over))
		over += v3s16(0, 1, 0);
	const MapNode n = data->m_vmanip.getNodeNoExNoEmerge(p);
	return encode_light(getFaceLight(n, data->m_vmanip.getNodeNoExNoEmerge(over), nodedef), nodedef->get(n).light_source);
}

void MapblockMeshGenerator::drawGround(const ground::Top &top)
{
	using ground::STEPS;
	if (data->m_smooth_lighting)
		getSmoothLightFrame(s16(top.below));
	// (its corners' light, kept while it's drawn: the light frame's this node's)
	m_corner_lights.begin();
	struct Ending { CornerLights &c; ~Ending() { c.end(); } } ending{ m_corner_lights };
	const v3s16 p = blockpos_nodes + cur_node.p;
	// the air over it, past any cut node there (a ridge pushed up onto it),
	// and over its column's top, a slice's (natural ground under its top)
	v3s16 over = p + v3s16(0, 1 + top.below, 0);
	while (cutShape(over))
		over += v3s16(0, 1, 0);
	const video::SColor flat = encode_light(getFaceLight(cur_node.n,
			data->m_vmanip.getNodeNoExNoEmerge(over), nodedef),
			cur_node.f->light_source);
	TileSpec tiles[6];
	for (int face = 0; face < 6; face++) {
		getTile(tile_dirs[face], &tiles[face]);
		for (auto &layer : tiles[face].layers)
			layer.material_flags |= MATERIAL_FLAG_BACKFACE_CULLING;
	}

	// node coordinates (from its centre, BS) of voxel corner (x, h, z), in sixteenths
	auto at = [](int x, int h, int z) {
		return v3f((x / float(STEPS) - 0.5f) * BS, (h / float(STEPS) - 0.5f) * BS,
				(z / float(STEPS) - 0.5f) * BS);
	};
	auto quad = [&](int face, const std::array<v3f, 4> &q, const std::function<v2f(const v3f &)> &uv) {
		voxelQuad(tiles[face], face, q, uv, flat);
	};
	const auto top_uv = [](const v3f &q) { return v2f(q.X / BS + 0.5f, 0.5f - q.Z / BS); };
	// a riser facing `face`, between heights low..high, from (x0, z0) to (x1, z1)
	// A riser stands for `detail` fine ones, one a fine column. A gentle slope's fine
	// risers are a sixteenth or two: the top of the side's texture, a grass side's
	// green, the ground's own top. So a riser whose fine ones are that low is drawn
	// with the top's texture (lit as a side). Drawn as a thin strip of the side's
	// texture stretched over it, the far-off mipmaps averaged the side's whole
	// texture into it, its dirt and all: near, green, further off, brown. And coarser
	// (its own height, the side's texture from its top), a gentle slope's coarse
	// risers were the side's dirt where its detail changed. Steeper, a fine riser
	// shows the side's soil, and so does it: the far view's rule too (far/land/mesh.cpp: topsoil).
	const int detail = std::max<int>(data->m_detail, 1);
	auto riser = [&](int face, int x0, int z0, int x1, int z1, int low, int high) {
		const bool along_x = z0 == z1;
		const float sense = (face == 3 || face == 4) ? -1.f : 1.f; // the cube's u runs this way
		const float edge = (high / float(STEPS) - 0.5f) * BS;
		const bool gentle = high - low <= GENTLE_RISE * detail;
		voxelQuad(gentle ? tiles[0] : tiles[face], face,
				{ at(x0, high, z0), at(x1, high, z1), at(x1, low, z1), at(x0, low, z0) },
				[&](const v3f &q) {
			const float u = (along_x ? q.X : q.Z) / BS * sense + 0.5f;
			return v2f(u, (edge - q.Y) / BS);
		}, flat);
	};

	// the tops: rectangles of one height, grown along x then z (sprint 85: a
	// run along x a row, a flat node was 16 quads and most of a block's
	// vertices were its ground)
	// (only where its surface lies in this block: not under the field, a
	// slice's, nor where the block below takes it)
	bool done[STEPS][STEPS] = {};
	for (int z = 0; z < STEPS; z++)
		for (int x = 0; x < STEPS; x++) {
			if (done[x][z] || !top.surface[x][z])
				continue;
			const int h = top.cells[x][z];
			int x1 = x + 1;
			while (x1 < STEPS && !done[x1][z] && top.surface[x1][z] && top.cells[x1][z] == h)
				x1++;
			int z1 = z + 1;
			for (bool grows = true; z1 < STEPS && grows; z1 += grows) {
				for (int i = x; i < x1 && grows; i++)
					grows = !done[i][z1] && top.surface[i][z1] && top.cells[i][z1] == h;
			}
			for (int i = x; i < x1; i++)
				for (int j = z; j < z1; j++)
					done[i][j] = true;
			quad(0, { at(x, h, z), at(x1, h, z), at(x1, h, z1), at(x, h, z1) }, top_uv);
		}

	// risers between columns, runs of one step along the edge between them
	for (int x = 0; x + 1 < STEPS; x++)
		for (int z = 0; z < STEPS;) {
			const int a = top.cells[x][z], b = top.cells[x + 1][z];
			int z1 = z + 1;
			if (a != b)
				while (z1 < STEPS && top.cells[x][z1] == a && top.cells[x + 1][z1] == b)
					z1++;
			// facing the lower side: +x if this one's higher
			if (a != b)
				riser(a > b ? 2 : 3, x + 1, z, x + 1, z1, std::min(a, b), std::max(a, b));
			z = z1;
		}
	for (int z = 0; z + 1 < STEPS; z++)
		for (int x = 0; x < STEPS;) {
			const int a = top.cells[x][z], b = top.cells[x][z + 1];
			int x1 = x + 1;
			if (a != b)
				while (x1 < STEPS && top.cells[x1][z] == a && top.cells[x1][z + 1] == b)
					x1++;
			if (a != b)
				riser(a > b ? 4 : 5, x, z + 1, x1, z + 1, std::min(a, b), std::max(a, b));
			x = x1;
		}

	// walls at the block's sides
	static constexpr int FACE[4] = { 3, 2, 5, 4 }; // −x, +x, −z, +z → tile_dirs
	bool open[4];
	for (int s = 0; s < 4; s++)
		open[s] = cutShape(p + v3s16(ground::SIDE_DIR[s][0], 0, ground::SIDE_DIR[s][1]));
	const std::array<std::array<int, STEPS>, 4> under = wallBottoms(top, open);
	for (int s = 0; s < 4; s++) {
		const bool along_x = s >= 2;
		const int edge = (s == 1 || s == 3) ? STEPS : 0;
		// the column along side s at k (from its first corner: 0 or 1 along
		// it): its top, and how low the wall goes (against a cut node, down to
		// the base: it may not cover the side)
		auto span = [&](int k) {
			const int x = along_x ? k : (edge ? STEPS - 1 : 0), z = along_x ? (edge ? STEPS - 1 : 0) : k;
			return std::make_pair(under[s][k], int(top.cells[x][z]));
		};
		for (int k = 0; k < STEPS;) {
			const auto [low, h] = span(k);
			int k1 = k + 1;
			while (k1 < STEPS && span(k1) == std::make_pair(low, h))
				k1++; // a run of one wall
			if (h > low) {
				if (along_x)
					riser(FACE[s], k, edge, k1, edge, low, h);
				else
					riser(FACE[s], edge, k, edge, k1, low, h);
			}
			k = k1;
		}
	}
}

/*
	Terraverse: how low each wall at a ground node's sides goes, by voxel
	along the side. Down to where the neighbour stands no lower than
	(Top::beside), a sloped line along the side, or to its base against a
	cut node; and lower, to where the neighbour is drawn, if that's coarser
	(coarsen: flat at its cells' mean). Against a coarser neighbour, a wall
	to the sloped line left a triangle open under it at each corner, the far
	land showing through, along the ring where meshes change detail. Inside
	this mesh the neighbour's at this mesh's detail; past it, in another
	mesh, at any.
*/
static_assert(ground::STEPS == shape::STEPS, "a ground voxel is a cut one's: wallBottoms is declared in the latter");
std::array<std::array<int, shape::STEPS>, 4> MapblockMeshGenerator::wallBottoms(
		const ground::Top &top, const bool (&open)[4]) const
{
	using ground::STEPS;
	static constexpr u8 DETAILS[] = { 1, 2, 4, 8, 16 }; // detail::Rings's
	const v3s16 p = blockpos_nodes + cur_node.p;
	std::array<std::array<int, STEPS>, 4> out;
	for (int s = 0; s < 4; s++) {
		for (int k = 0; k < STEPS; k++)
			out[s][k] = open[s] ? 0 : top.beside(s, k);
		if (open[s])
			continue;
		const v3s16 dir(ground::SIDE_DIR[s][0], 0, ground::SIDE_DIR[s][1]);
		const v3s16 there = cur_node.p + dir; // in this mesh's nodes
		const bool inside = there.X >= 0 && there.Z >= 0 && there.X < data->m_side_length && there.Z < data->m_side_length;
		if (inside && data->m_detail <= 1)
			continue; // drawn as finely as this: no lower than the line
		// their surface: in the node beside this one, or the one under it (a
		// column a node lower), its heights then a node down from this one's
		const ground::Top *theirs = groundTop(p + dir);
		int down = 0;
		if (!theirs) {
			theirs = groundTop(p + dir - v3s16(0, 1, 0));
			down = STEPS;
		}
		if (!theirs)
			continue;
		for (u8 g : DETAILS) {
			if (g <= 1 || (inside && g != data->m_detail))
				continue;
			const ground::Top drawn = detail::coarsen(*theirs, g);
			for (int k = 0; k < STEPS; k++) {
				// their column against this side at k: on their far edge
				const bool along_x = s >= 2;
				const int x = along_x ? k : (s == 0 ? STEPS - 1 : 0), z = along_x ? (s == 2 ? STEPS - 1 : 0) : k;
				out[s][k] = std::min(out[s][k], std::max(0, int(drawn.cells[x][z]) - down - ground::EDGE));
			}
		}
	}
	return out;
}

void MapblockMeshGenerator::voxelQuad(const TileSpec &tile, int face, std::array<v3f, 4> q,
		const std::function<v2f(const v3f &)> &uv, video::SColor flat)
{
	const v3f normal = v3f::from(tile_dirs[face]);
	if ((q[1] - q[0]).crossProduct(q[3] - q[0]).dotProduct(normal) < 0)
		std::swap(q[1], q[3]);
	video::S3DVertex vertices[4];
	for (int k = 0; k < 4; k++) {
		video::S3DVertex &v = vertices[k];
		v.Pos = q[k] + cur_node.origin;
		v.Normal = normal;
		if (data->m_smooth_lighting) {
			// a top or a side is lit by the air over its cell: blended by its
			// height, a thin layer low in its cell (a rut's ridge, its edge)
			// took the light of the ground under the cell, black
			v3f lit = q[k];
			if (normal.Y > -0.5f) {
				lit.Y = 0.5f * BS;
				v.Color = m_corner_lights.at(face, lit, [&] { return blendLightColor(lit, normal); });
			} else {
				v.Color = blendLightColor(lit, normal); // (a bottom's: by its height, not kept)
			}
		} else {
			v.Color = flat;
		}
		v.TCoords = tile.world_aligned ? worldAlignedUV(face, uv(q[k]), cur_node.p, tile.layers[0].scale) : uv(q[k]);
	}
	collector->append(tile, vertices, 4, quad_indices, 6);
}

const shape::Shape *MapblockMeshGenerator::cutShape(v3s16 p) const
{
	if (m_shape_at.empty())
		return nullptr;
	const VoxelArea &area = data->m_vmanip.m_area;
	if (area.contains(p))
		return m_shape_at[(size_t)area.index(p)];
	// (past the area: none are kept there, but a lookup's honest)
	const auto it = data->m_shapes.find(p);
	return it == data->m_shapes.end() ? nullptr : &it->second;
}

/*
	Terraverse: a cut node (shape::Shape): each face of a sixteenth that's
	open, merged into rectangles a plane at a time. Open: the next sixteenth
	is empty, or, at the node's side, what's across doesn't cover it (a
	whole opaque cube that isn't smoothed ground, the same material whole,
	or a cut node's sixteenth there). Textured as the cube is, so a cut
	block looks carved from it.
*/
void MapblockMeshGenerator::drawShape(const shape::Shape &s)
{
	using shape::STEPS;
	bool lit_frame = false; // (its smooth light, worked out once it shows a face: most of a cut floor's nodes show one)
	const v3s16 p = blockpos_nodes + cur_node.p;
	auto at = [](int v) { return (v / float(STEPS) - 0.5f) * BS; };
	// the cube's face mapping, per face (tile_dirs): u, v from node coordinates
	static const std::function<v2f(const v3f &)> UV[6] = {
		[](const v3f &q) { return v2f(q.X / BS + 0.5f, 0.5f - q.Z / BS); },
		[](const v3f &q) { return v2f(q.X / BS + 0.5f, q.Z / BS + 0.5f); },
		[](const v3f &q) { return v2f(q.Z / BS + 0.5f, 0.5f - q.Y / BS); },
		[](const v3f &q) { return v2f(0.5f - q.Z / BS, 0.5f - q.Y / BS); },
		[](const v3f &q) { return v2f(0.5f - q.X / BS, 0.5f - q.Y / BS); },
		[](const v3f &q) { return v2f(q.X / BS + 0.5f, 0.5f - q.Y / BS); },
	};

	// its rows, read once (sprint 202): at quarters when it's held so (a block built by parts), a sixteenth's
	// otherwise. A side whose neighbour is at quarters too (or not cut) is found and drawn on the 4³ grid: 64
	// cells, not 4096
	const std::optional<uint64_t> quarters = s.finer() ? std::nullopt : s.quarters();
	uint16_t rows[STEPS][STEPS];
	bool rows_read = false; // (at sixteenths only once a side needs them: one beside something cut finer)
	uint16_t coarse_rows[shape::QUARTERS][shape::QUARTERS];
	if (quarters)
		for (int y = 0; y < shape::QUARTERS; y++)
			for (int z = 0; z < shape::QUARTERS; z++)
				coarse_rows[y][z] = uint16_t(*quarters >> ((y * shape::QUARTERS + z) * shape::QUARTERS) & 0xF);

	for (int face = 0; face < 6; face++) {
		const v3s16 d = tile_dirs[face];
		const int axis = d.X ? 0 : d.Y ? 1 : 2;
		const int sign = d.X + d.Y + d.Z;
		const int ua = axis == 0 ? 2 : 0, va = axis == 1 ? 2 : 1; // the plane's axes

		// what's across this side
		const v3s16 p2 = p + d;
		const MapNode across = data->m_vmanip.getNodeNoExNoEmerge(p2);
		const shape::Shape *across_cut = cutShape(p2);
		const ContentFeatures &f2 = nodedef->get(across);
		const bool covered = !across_cut && (across.getContent() == CONTENT_IGNORE
				|| ((across.getContent() == cur_node.n.getContent() || NDT_solidness[f2.drawtype] == 2)
					&& !groundTop(p2)));
		// every open face toward d at once, a row of sixteenths at a time: bit x of faces[y][z] is the face of
		// sixteenth (x, y, z), filled with the next one toward d empty. (Asked a sixteenth at a time, six faces of
		// every cut node, it was an eighth of the game's time: sprint 131's profile.)
		// at quarters (n 4, each cell 4 sixteenths) where both sides are, else at sixteenths
		const std::optional<uint64_t> across_quarters = !quarters ? std::nullopt :
				!across_cut ? std::optional<uint64_t>(covered ? ~uint64_t(0) : 0) :
				across_cut->finer() ? std::nullopt : across_cut->quarters();
		const int n = across_quarters ? shape::QUARTERS : STEPS, scale = STEPS / n;
		if (!across_quarters && !rows_read) {
			for (int y = 0; y < STEPS; y++)
				for (int z = 0; z < STEPS; z++)
					rows[y][z] = s.row(y, z);
			rows_read = true;
		}
		const uint16_t full = uint16_t((1u << n) - 1);
		const auto row = [&](int y, int z) { return across_quarters ? coarse_rows[y][z] : rows[y][z]; };
		const uint16_t edge = covered ? full : 0; // what's across, where it's not cut: all or nothing
		const auto acrossRow = [&](int y, int z) -> uint16_t {
			if (across_quarters)
				return uint16_t(*across_quarters >> ((y * shape::QUARTERS + z) * shape::QUARTERS) & 0xF);
			return across_cut ? across_cut->row(y, z) : edge;
		};
		uint16_t faces[STEPS][STEPS];
		uint16_t planes = 0;
		for (int y = 0; y < n; y++)
			for (int z = 0; z < n; z++) {
				const uint16_t r = row(y, z);
				uint16_t next;
				if (axis == 0)
					next = sign > 0 ? uint16_t((r >> 1 | (acrossRow(y, z) & 1) << (n - 1)) & full)
							: uint16_t((r << 1 | (acrossRow(y, z) >> (n - 1) & 1)) & full);
				else if (axis == 1)
					next = sign > 0 ? (y + 1 < n ? row(y + 1, z) : acrossRow(0, z))
							: (y > 0 ? row(y - 1, z) : acrossRow(n - 1, z));
				else
					next = sign > 0 ? (z + 1 < n ? row(y, z + 1) : acrossRow(y, 0))
							: (z > 0 ? row(y, z - 1) : acrossRow(y, n - 1));
				faces[y][z] = r & uint16_t(~next);
				// which planes along the axis have a face: bit a, plane a (on x, the faces' own bits)
				if (faces[y][z])
					planes |= axis == 0 ? faces[y][z] : uint16_t(1u << (axis == 1 ? y : z));
			}
		if (!planes)
			continue;
		// whether plane a has a face at (u, v) of its own axes (ua, va)
		const auto face_at = [&](int a, int u, int v) {
			int c[3];
			c[axis] = a;
			c[ua] = u;
			c[va] = v;
			return (faces[c[1]][c[2]] >> c[0] & 1) != 0;
		};

		if (data->m_smooth_lighting && !lit_frame) {
			getSmoothLightFrame();
			lit_frame = true;
		}
		TileSpec tile;
		getTile(d, &tile);
		for (auto &layer : tile.layers)
			layer.material_flags |= MATERIAL_FLAG_BACKFACE_CULLING;
		// across cut or smoothed ground (which holds no light: it's its
		// material's), the light above it (see getSmoothLightCorner)
		MapNode lit = across;
		for (v3s16 q = p2; cutShape(q) || groundTop(q);)
			lit = data->m_vmanip.getNodeNoExNoEmerge(q += v3s16(0, 1, 0));
		const video::SColor flat = encode_light(getFaceLight(cur_node.n, lit, nodedef),
				cur_node.f->light_source);

		for (int a = 0; a < n; a++) {
			if (!(planes >> a & 1))
				continue; // (most of a cut node's planes have nothing: skipped before the mask's made)
			bool mask[STEPS][STEPS];
			for (int u = 0; u < n; u++)
				for (int v = 0; v < n; v++)
					mask[u][v] = face_at(a, u, v);
			// the plane's rectangles: a run along v, grown along u
			const int plane = a + (sign > 0 ? 1 : 0);
			for (int u = 0; u < n; u++)
				for (int v = 0; v < n;) {
					if (!mask[u][v]) {
						v++;
						continue;
					}
					int v1 = v + 1;
					while (v1 < n && mask[u][v1])
						v1++;
					int u1 = u + 1;
					while (u1 < n && std::all_of(&mask[u1][v], &mask[u1][v1], [](bool b) { return b; }))
						u1++;
					for (int i = u; i < u1; i++)
						std::fill(&mask[i][v], &mask[i][v1], false);
					auto corner = [&](int cu, int cv) {
						v3f c;
						c[axis] = at(plane * scale);
						c[ua] = at(cu * scale);
						c[va] = at(cv * scale);
						return c;
					};
					voxelQuad(tile, face, { corner(u, v), corner(u1, v), corner(u1, v1), corner(u, v1) },
							UV[face], flat);
					v = v1;
				}
		}
	}
}

/*
	Terraverse, an atlas: a cut cell's cut faces (planet::Atlas::cut): each
	plane across its node, as much of it as the other planes keep, where
	what's across (MeshMakeData::m_cuts) shows it; textured as the node's face
	the plane most faces. Their triangles are on the planes, so clipping
	(bendOntoAtlas) keeps them whole. Drawn from both sides (no backface
	culling): which way round they wind doesn't matter.
*/
void MapblockMeshGenerator::drawCutFace()
{
	if (!data->m_atlas)
		return;
	const v3s16 at = blockpos_nodes + cur_node.p;
	const auto found = data->m_cuts.find(at);
	if (found == data->m_cuts.end())
		return;
	const std::optional<planet::Atlas::Cut> cut = data->m_atlas->cut({ at.X, at.Y, at.Z });
	if (!cut || cut->planes.size() != found->second.size())
		throw BaseException("mesh: a cell read as cut isn't cut so");
	bool lit = false;
	for (size_t k = 0; k < cut->planes.size(); k++) {
		const MapNode across = found->second[k];
		if (across.getContent() == cur_node.n.getContent() || across.getContent() == CONTENT_IGNORE)
			continue;
		const ContentFeatures &f2 = nodedef->get(across);
		if (NDT_solidness[f2.drawtype] == 2 || cur_node.f->sameLiquidRender(f2))
			continue;
		const std::vector<v3f> points = cutFace(*cut, k);
		if (points.size() < 3)
			continue;
		const planet::Atlas::Cut::Plane &plane = cut->planes[k];
		const int a = plane.axis(), b = (a + 1) % 3, c = (a + 2) % 3;
		v3s16 dir(0, 0, 0);
		(a == 0 ? dir.X : a == 1 ? dir.Y : dir.Z) = plane.normal[a] > 0 ? -1 : 1;
		TileSpec tile;
		getTile(dir, &tile);
		const int face = a == 1 ? (dir.Y > 0 ? 0 : 1) : a == 0 ? (dir.X > 0 ? 2 : 3) : (dir.Z > 0 ? 4 : 5); // tile_dirs
		const v3f out = -v3f(plane.normal[0], plane.normal[1], plane.normal[2]);
		if (data->m_smooth_lighting && !lit) {
			getSmoothLightFrame();
			lit = true;
		}
		const video::SColor flat = encode_light(getFaceLight(cur_node.n, across, nodedef), cur_node.f->light_source);
		std::vector<video::S3DVertex> vertices(points.size());
		for (size_t i = 0; i < points.size(); i++) {
			const v3f &p = points[i];
			const f32 d[3] = { p.X, p.Y, p.Z };
			video::S3DVertex &v = vertices[i];
			v.Pos = p * BS + cur_node.origin;
			v.Normal = out;
			v.Color = data->m_smooth_lighting ? blendLightColor(p * BS) : flat;
			const v2f uv(d[b] + 0.5f, 0.5f - d[c]);
			v.TCoords = tile.world_aligned ? worldAlignedUV(face, uv, cur_node.p, tile.layers[0].scale) : uv;
		}
		std::vector<u16> indices;
		for (u16 i = 1; i + 1 < points.size(); i++)
			indices.insert(indices.end(), { 0, i, (u16)(i + 1) });
		collector->append(tile, vertices.data(), vertices.size(), indices.data(), indices.size());
	}
}

// One of a cut's faces: its plane through the node (where it crosses the
// cube's twelve edges, in order round it), less what its other planes cut
// off. Node coordinates, from its centre.
std::vector<v3f> MapblockMeshGenerator::cutFace(const planet::Atlas::Cut &cut, size_t k)
{
	const planet::Atlas::Cut::Plane &plane = cut.planes[k];
	const v3f n(plane.normal[0], plane.normal[1], plane.normal[2]);
	std::vector<v3f> points;
	for (int axis = 0; axis < 3; axis++) {
		if (std::abs(plane.normal[axis]) < 1e-12)
			continue;
		const int b = (axis + 1) % 3, c = (axis + 2) % 3;
		for (int e = 0; e < 4; e++) {
			double d[3];
			d[b] = e & 1 ? 0.5 : -0.5;
			d[c] = e & 2 ? 0.5 : -0.5;
			d[axis] = -(plane.normal[b] * d[b] + plane.normal[c] * d[c] + plane.offset) / plane.normal[axis];
			if (d[axis] >= -0.5 && d[axis] <= 0.5)
				points.emplace_back(d[0], d[1], d[2]);
		}
	}
	if (points.size() < 3)
		return {};
	v3f middle;
	for (const v3f &p : points)
		middle += p;
	middle /= (f32)points.size();
	const v3f e1 = (std::abs(n.X) < 0.9f ? v3f(1, 0, 0) : v3f(0, 1, 0)).crossProduct(n).normalize();
	const v3f e2 = n.crossProduct(e1);
	std::sort(points.begin(), points.end(), [&](const v3f &p, const v3f &q) {
		return std::atan2((p - middle).dotProduct(e2), (p - middle).dotProduct(e1)) >
				std::atan2((q - middle).dotProduct(e2), (q - middle).dotProduct(e1));
	});
	// less the other planes' cuts (Sutherland–Hodgman)
	for (size_t o = 0; o < cut.planes.size(); o++) {
		if (o == k)
			continue;
		const planet::Atlas::Cut::Plane &other = cut.planes[o];
		std::vector<v3f> next;
		for (size_t i = 0; i < points.size(); i++) {
			const v3f &p0 = points[i], &p1 = points[(i + 1) % points.size()];
			const double f0 = other.at(p0.X, p0.Y, p0.Z), f1 = other.at(p1.X, p1.Y, p1.Z);
			if (f0 >= 0)
				next.push_back(p0);
			if ((f0 >= 0) != (f1 >= 0))
				next.push_back(p0 + (p1 - p0) * (f32)(f0 / (f0 - f1)));
		}
		points = std::move(next);
		if (points.size() < 3)
			return {};
	}
	return points;
}

void MapblockMeshGenerator::generate()
{
	ZoneScoped;

	// getNodeRefUnsafeCheckFlags can be used for nodes up to 3 away
	// Also see MeshMakeData::fillBlockDataBegin and MeshMakeData::fillSingleNode
	// Currently all drawtypes use at most nodes one away except for NDT_PLANTLIKE_ROOTED
	// which reads nodes at y+2 for getSmoothLightFrame
	assert(data->m_vmanip.m_area.contains(blockpos_nodes - 3));
	assert(data->m_vmanip.m_area.contains(blockpos_nodes + v3s16(data->m_side_length + 2)));

	std::map<const char *, size_t> made;
	std::map<const char *, std::chrono::steady_clock::duration> took; // Terraverse: and in time, for the debugger

	for (cur_node.p.Z = 0; cur_node.p.Z < data->m_side_length; cur_node.p.Z++)
	for (cur_node.p.Y = 0; cur_node.p.Y < data->m_side_length; cur_node.p.Y++)
	for (cur_node.p.X = 0; cur_node.p.X < data->m_side_length; cur_node.p.X++) {
		cur_node.n = data->m_vmanip.getNodeRefUnsafeCheckFlags(blockpos_nodes + cur_node.p);
		content_t c = cur_node.n.getContent();
		if (c == CONTENT_AIR)
			continue;
		const s32 side = data->m_side_length; // Terraverse: read, not drawn
		if (!data->m_hidden.empty() &&
				data->m_hidden[(cur_node.p.Z * side + cur_node.p.Y) * side + cur_node.p.X])
			continue;
		cur_node.f = &nodedef->get(cur_node.n);
		// Terraverse: what each kind of node costs in vertices, for the profiler
		const size_t before = collectedVertices();
		const auto start = std::chrono::steady_clock::now();
		drawNode();
		const auto spent = std::chrono::steady_clock::now() - start;
		const char *kind = cur_node.f->drawtype == NDT_NORMAL && cutShape(blockpos_nodes + cur_node.p) ?
				"cut ground" : drawtypeName(cur_node.f->drawtype);
		made[kind] += collectedVertices() - before;
		took[kind] += spent;
	}
	{
		const size_t before = collectedVertices();
		const auto start = std::chrono::steady_clock::now();
		drawSpots();
		made["spots"] += collectedVertices() - before;
		took["spots"] += std::chrono::steady_clock::now() - start;
	}
	for (const auto &[kind, n] : made)
		g_profiler->add(std::string("Mesh vertices: ") + kind + " [#]", n);
	for (const auto &[kind, t] : took)
		trace::count(std::string("Mesh time: ") + kind + " [us]",
				std::chrono::duration<double, std::micro>(t).count(), trace::Fold::Sum);
}

size_t MapblockMeshGenerator::collectedVertices() const
{
	size_t n = 0;
	for (const auto &layer : collector->prebuffers)
		for (const PreMeshBuffer &b : layer)
			n += b.vertices.size();
	return n;
}

const char *MapblockMeshGenerator::drawtypeName(NodeDrawType t)
{
	switch (t) {
	case NDT_NORMAL: return "solid";
	case NDT_LIQUID: case NDT_FLOWINGLIQUID: return "liquid";
	case NDT_ALLFACES: case NDT_ALLFACES_OPTIONAL: return "leaves";
	case NDT_PLANTLIKE: case NDT_PLANTLIKE_ROOTED: return "plantlike";
	case NDT_NODEBOX: return "nodebox";
	case NDT_MESH: return "mesh";
	default: return "other";
	}
}

