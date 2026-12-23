// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#pragma once

#include <functional>

#include "library/platform/base/irrlichttypes.h"
#include "src/client/render/map/march/drawn.h"
#include "irr_ptr.h"
#include "IMesh.h"
#include "CMeshBuffer.h"
#include "src/client/render/map/mesh/near_buffer.h"
#include "src/client/views/game/sward/herb.h"

#include "src/engine/platform/util/math/numeric.h"
#include "src/client/render/textures/tile.h"
#include "src/engine/runtime/state/map/voxel/voxel.h"
#include "library/universe/form/shape/shape.h"
#include "library/universe/worlds/sim/flora/plot/plot.h"
#include <unordered_map>
#include <map>

namespace video {
	class IVideoDriver;
}

class Client;
class NodeDefManager;
class IShaderSource;
class ITextureSource;
struct LightPair;

/*
	Mesh making stuff
*/



namespace planet { class Atlas; }

namespace crops { class Crops; }

struct MeshMakeData
{
	VoxelManipulator m_vmanip;

	// base pos of meshgen area, in blocks
	v3s16 m_blockpos = v3s16(-1337,-1337,-1337);
	// size of meshgen area, in nodes.
	// vmanip will have at least an extra 1 node onion layer.
	// area is expected to fit into mesh grid cell.
	u16 m_side_length;
	// vertex positions will be relative to this grid
	MeshGrid m_mesh_grid;

	// relative to blockpos
	v3s16 m_crack_pos_relative = v3s16(-1337,-1337,-1337);
	// Terraverse: nodes of the area (relative to blockpos) that are read,
	// never drawn: an atlas's seam inside a block, holding what lies across
	// it (QueuedMeshUpdate::halo). Empty, or one per node of the area.
	std::vector<bool> m_hidden;
	// Terraverse, an atlas: what each cut cell's cut faces show across, a
	// node for each of its planes (QueuedMeshUpdate::cuts), by its node (absolute)
	std::unordered_map<v3s16, std::vector<MapNode>> m_cuts;
	// Terraverse: an atlas's: the mesh is bent onto the planet (bendOntoAtlas)
	const planet::Atlas *m_atlas = nullptr;
	// Terraverse: the cut nodes of the area and its margin, by node (absolute)
	std::unordered_map<v3s16, shape::Shape> m_shapes;
	// Terraverse: where its natural ground stands in its loose nodes (ground::Rises), by node (absolute)
	std::unordered_map<v3s16, s8> m_rises;
	// Terraverse (sprint 171): the quarter grid's plants of the area and its margin, by ground node (absolute), the
	// table they're drawn by (none: not drawn) and the time they're drawn at (game minutes)
	std::vector<std::pair<v3s16, plot::Plot>> m_plots;
	std::shared_ptr<const crops::Crops> m_crops;
	u32 m_now = 0;
	// Terraverse: the small plants footed in the area, by their foot (absolute)
	float m_ao_gamma_inv = 0.0f;
	// Terraverse (sprint 85): how coarsely cut and smoothed ground is drawn
	// far off: sixteenths a drawn step (1 near, 2, 4, 8, 16 whole nodes: detail::Rings)
	u8 m_detail = 1;
	bool m_smooth_lighting = false;
	bool m_enable_water_reflections = false;
	bool m_enable_waving_water = false;

	const NodeDefManager *m_nodedef;

	MeshMakeData(const NodeDefManager *ndef, u16 side_lingth, MeshGrid mesh_grid);

	/*
		Copy block data manually (to allow optimizations by the caller)
	*/
	void fillBlockDataBegin(const v3s16 &blockpos);

	/*
		Prepare block data for rendering a single node located at (0,0,0).
	*/
	void fillSingleNode(MapNode data, MapNode padding = MapNode(CONTENT_AIR));

	/*
		Set the (node) position of a crack
	*/
	void setCrack(int crack_level, v3s16 crack_pos);
};

// Terraverse: how many map blocks round a mesh it reads, across and up and
// down: the ground's field reads a column's surface up to ground::REACH over
// and under a block it cuts, which is that far again under its top
constexpr s16 MESH_HALO = 1, MESH_HALO_Y = 2;


// represents a triangle as indexes into the vertex buffer in SMeshBuffer
class MeshTriangle
{
public:
	scene::SMeshBuffer *buffer;
	u16 p1, p2, p3;
	v3f centroid;
	float areaSQ;

	void updateAttributes()
	{
		v3f v1 = buffer->getPosition(p1);
		v3f v2 = buffer->getPosition(p2);
		v3f v3 = buffer->getPosition(p3);

		centroid = (v1 + v2 + v3) / 3;
		areaSQ = (v2-v1).crossProduct(v3-v1).getLengthSQ() / 4;
	}

	v3f getNormal() const {
		v3f v1 = buffer->getPosition(p1);
		v3f v2 = buffer->getPosition(p2);
		v3f v3 = buffer->getPosition(p3);

		return (v2-v1).crossProduct(v3-v1);
	}
};

/**
 * Implements a binary space partitioning tree
 * See also: https://en.wikipedia.org/wiki/Binary_space_partitioning
 */
class MapBlockBspTree
{
public:
	MapBlockBspTree() {}

	void buildTree(const std::vector<MeshTriangle> *triangles, u16 side_lingth);

	void traverse(v3f viewpoint, std::vector<s32> &output) const
	{
		traverse(root, viewpoint, output);
	}

private:
	// Tree node definition;
	struct TreeNode
	{
		v3f normal;
		v3f origin;
		std::vector<s32> triangle_refs;
		s32 front_ref;
		s32 back_ref;

		TreeNode() = default;
		TreeNode(v3f normal, v3f origin, const std::vector<s32> &triangle_refs, s32 front_ref, s32 back_ref) :
				normal(normal), origin(origin), triangle_refs(triangle_refs), front_ref(front_ref), back_ref(back_ref)
		{}
	};


	s32 buildTree(v3f normal, v3f origin, float delta, const std::vector<s32> &list, u32 depth);
	void traverse(s32 node, v3f viewpoint, std::vector<s32> &output) const;

	const std::vector<MeshTriangle> *triangles = nullptr; // this reference is managed externally
	std::vector<TreeNode> nodes; // list of nodes
	s32 root = -1; // index of the root node
};

/*
 * PartialMeshBuffer
 *
 * Attach alternate `Indices` to an existing mesh buffer, to make it possible to use different
 * indices with the same vertex buffer.
 */
class PartialMeshBuffer
{
public:
	PartialMeshBuffer(scene::SMeshBuffer *buffer, std::vector<u16> &&vertex_indices) :
			m_buffer(buffer), m_indices(make_irr<scene::SIndexBuffer>())
	{
		m_indices->Data = std::move(vertex_indices);
		m_indices->MappingHint = scene::EHM_STATIC;
	}

	auto *getBuffer() const { return m_buffer; }

	void draw(video::IVideoDriver *driver) const;

private:
	scene::SMeshBuffer *m_buffer;
	irr_ptr<scene::SIndexBuffer> m_indices;
};

/*
	Holds a mesh for a mapblock.

	Besides the SMesh*, this contains information used fortransparency sorting
	and texture animation.
	For example:
	- cracks
	- day/night transitions
*/
class MapBlockMesh
{
public:
	// Builds the mesh given
	MapBlockMesh(Client *client, MeshMakeData *data);
	~MapBlockMesh();

	// Main animation function, parameters:
	//   faraway: whether the block is far away from the camera (~50 nodes)
	//   time: the global animation time, 0 .. 60 (repeats every minute)
	//   daynight_ratio: 0 .. 1000
	//   crack: -1 .. CRACK_ANIMATION_LENGTH (-1 for off)
	// Returns true if anything has been changed.
	bool animate(bool faraway, float time, int crack, u32 daynight_ratio);

	/// @warning ClientMap requires that the vertex and index data is not modified
	scene::IMesh *getMesh()
	{
		return m_mesh[0].get();
	}

	/// @param layer layer index
	/// @warning ClientMap requires that the vertex and index data is not modified
	scene::IMesh *getMesh(u8 layer)
	{
		assert(layer < MAX_TILE_LAYERS);
		return m_mesh[layer].get();
	}


	/// @return true if the mesh contains nothing to draw
	// Terraverse: every vertex it has, every layer: what drawing it the first
	// time uploads to the GPU (Client takes new meshes by this, a frame's worth at a time)
	u32 vertexCount() const
	{
		u32 n = 0;
		for (const auto &mesh : m_mesh)
			if (mesh)
				for (u32 i = 0; i < mesh->getMeshBufferCount(); i++)
					n += mesh->getMeshBuffer(i)->getVertexCount();
		return n;
	}

	// Terraverse: to the GPU now, rather than when first drawn: a mesh taken
	// out of sight went up later with everything else turned to (a forest
	// behind you, all at once)
	// Its opaque buffers' copies in RAM let go of then (NearBuffer), unless
	// the map merges them each frame (off a planet, the small ones).
	// A buffer at a time, while `more` says so (sprint 133: a forest block's
	// dozen buffers in one frame were 18 ms): whether it's all on the card.
	// Asked again, it goes on where it stopped.
	bool upload(video::IVideoDriver *driver, const std::shared_ptr<march::Pool> &ground, const std::function<bool()> &more);

	// What it holds (NearMeshes reports them).
	struct Held
	{
		size_t ram = 0;         // opaque, in RAM still (small ones the map merges, or the driver draws from RAM)
		size_t card = 0;        // opaque, on the card alone
		size_t unpacked = 0;    // of those, kept as built (S3DVertex: NearBuffer)
		size_t transparent = 0; // kept in RAM: re-sorted as the camera moves
	};
	Held held() const;
	// Its buffers on the card alone marked used, so the driver never lets one
	// go unused: false if it did anyway (drawn, it would upload nothing: made again).
	bool touch(video::IVideoDriver *driver) const;

	bool isEmpty() const
	{
		if (!m_transparent_triangles.empty() || m_field || m_ground || !m_herbs.empty())
			return false;
		for (auto &mesh : m_mesh) {
			for (u32 i = 0; i < mesh->getMeshBufferCount(); i++) {
				if (mesh->getMeshBuffer(i)->getIndexCount() != 0)
					return false;
			}
		}
		return true;
	}

	// Terraverse: whether animate changes it (a texture animated, a crack): drawn by the CPU then, not map::GpuBlocks
	bool animated() const { return m_has_animation; }
	// Terraverse: whether it has triangles drawn in the transparent pass
	bool transparent() const { return !m_transparent_triangles.empty(); }

	bool isAnimationForced() const
	{
		return m_animation_force_timer == 0;
	}

	void decreaseAnimationForceTimer()
	{
		if(m_animation_force_timer > 0)
			m_animation_force_timer--;
	}

	/// Radius of the bounding-sphere, in BS-space.
	f32 getBoundingRadius() const { return m_bounding_radius; }

	/// Center of the bounding-sphere, in BS-space, relative to block pos.
	v3f getBoundingSphereCenter() const { return m_bounding_sphere_center; }

	/** Update transparent buffers to render towards the camera.
	 * @param group_by_buffers If true, triangles in the same buffer are batched
	 *     into the same PartialMeshBuffer, resulting in fewer draw calls, but
	 *     wrong order. Triangles within a single buffer are still ordered, and
	 *     buffers are ordered relative to each other (with respect to their nearest
	 *     triangle).
	 */
	void updateTransparentBuffers(v3f camera_pos, v3s16 block_pos, bool group_by_buffers);
	void consolidateTransparentBuffers();

	/// get the list of transparent buffers
	const std::vector<PartialMeshBuffer> &getTransparentBuffers() const
	{
		return m_transparent_buffers;
	}

	/**
	 * Texture layer in SMaterial where the crack texture is put
	 */
	static const int TEXTURE_LAYER_CRACK = 1;

	static float packCrackMaterialParam(int crack, u8 layer_scale)
	{
		// +1 so that the default MaterialTypeParam = 0 is a no-op,
		// since the shader needs to know when to actually apply the crack.
		u32 n = (layer_scale << 16) | (u16) (crack + 1);
		return n;
	}
	static std::pair<int, u8> unpackCrackMaterialParam(float param)
	{
		u32 n = param;
		return std::make_pair<int, u8>((n & 0xffff) - 1, (n >> 16) & 0xff);
	}

private:

	typedef std::pair<u8 /* layer index */, u32 /* buffer index */> MeshIndex;

	irr_ptr<scene::IMesh> m_mesh[MAX_TILE_LAYERS];
	ITextureSource *m_tsrc;
	IShaderSource *m_shdrsrc;

	f32 m_bounding_radius;
	v3f m_bounding_sphere_center;

	// Must animate() be called before rendering?
	bool m_has_animation;
	int m_animation_force_timer;

	// Animation info: cracks
	// Last crack value passed to animate()
	int m_last_crack;
	// Indicates which materials to apply the crack to
	std::vector<MeshIndex> m_crack_materials;

	// Animation info: texture animation
	// Maps mesh and mesh buffer indices to TileSpecs
	std::map<MeshIndex, AnimationInfo> m_animation_info;

	// Terraverse: its opaque buffers (owned by m_mesh), and below how many vertices one's kept in RAM
	std::vector<NearBuffer *> m_opaque;
	u32 m_keep_below = 0;
	u32 m_uploaded = 0; // Terraverse: its buffers on the card so far (upload), every layer's in turn
	// Terraverse: its natural ground as heights (sprint 135): made with it, and on the card once it's uploaded
	std::optional<march::Field> m_field;
	std::unique_ptr<march::Drawn> m_ground;
	bool m_detail_free = false;
	// Terraverse (2026-12-23): its small plants, handed over by the mesher to be drawn instanced (sward::Herb)
	std::vector<sward::Herb> m_herbs;
public:
	// Its ground drawn from its heights (march::Pass), once it's on the card; none if it has none
	// Its ground's textures (sprint 135), made now if it was handed on unsent (MeshUploads: past the range, sprint 164)
	const march::Drawn *ground(const std::shared_ptr<march::Pool> &textures);
	// Whether it has ground to draw (its textures made or still to be)
	bool hasGround() const { return m_ground || m_field; }
	// Whether it looks the same at every detail (all its ground's in its heights, which hold every level, and no cut
	// node): never made again for its detail (detail::Remaking)
	bool detailFree() const { return m_detail_free; }
	// Terraverse (2026-12-23): its small plants, not in its mesh: the grass draws them (sward::Herb)
	const std::vector<sward::Herb> &herbs() const { return m_herbs; }
private:

	// list of all semitransparent triangles in the mapblock
	std::vector<MeshTriangle> m_transparent_triangles;
	// Binary Space Partitioning tree for the block
	MapBlockBspTree m_bsp_tree;
	// Ordered list of references to parts of transparent buffers to draw
	std::vector<PartialMeshBuffer> m_transparent_buffers;
	// Is m_transparent_buffers currently in consolidated form?
	bool m_transparent_buffers_consolidated = false;
};

/*!
 * Encodes light of a node.
 * The result is not the final color, but a
 * half-baked vertex color.
 * You have to multiply the resulting color
 * with the node's color.
 *
 * \param light the first 8 bits are day light,
 * the last 8 bits are night light
 * \param emissive_light amount of light the surface emits,
 * from 0 to LIGHT_SUN.
 */
video::SColor encode_light(u16 light, u8 emissive_light);
video::SColor encode_light(LightPair light, u8 emissive_light);

// Compute light at node
u16 getInteriorLight(MapNode n, s32 increment, const NodeDefManager *ndef);

/*!
 * Returns the sunlight's color from the current
 * day-night ratio.
 */
void get_sunlight_color(video::SColorf *sunlight, u32 daynight_ratio);

/*!
 * Gives the final  SColor shown on screen.
 *
 * \param result output color
 * \param light first 8 bits are day light, second 8 bits are
 * night light
 */
void final_color_blend(video::SColor *result,
		u16 light, u32 daynight_ratio);

/*!
 * Gives the final  SColor shown on screen.
 *
 * \param result output color
 * \param data the half-baked vertex color
 * \param dayLight color of the sunlight
 */
void final_color_blend(video::SColor *result,
		const video::SColor &data, const video::SColorf &dayLight);

// Retrieves the TileSpec of a face of a node
// Adds MATERIAL_FLAG_CRACK if the node is cracked
// TileSpec should be passed as reference due to the underlying TileFrame and its vector
// TileFrame vector copy cost very much to client
void getNodeTileN(MapNode mn, const v3s16 &p, u8 tileindex, MeshMakeData *data, TileSpec &tile);
void getNodeTile(MapNode mn, const v3s16 &p, const v3s16 &dir, MeshMakeData *data, TileSpec &tile);

/// Return bitset of the sides of the mesh that consist of solid nodes only
/// Bits:
/// 0 0 -Z +Z -X +X -Y +Y
u8 get_solid_sides(MeshMakeData *data);
