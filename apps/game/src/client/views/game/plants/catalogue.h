// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "irr_ptr.h"
#include "library/base/irrlichttypes_bloated.h"
#include "library/life/flora/forest/forest.h"
#include "library/life/flora/derive/mesh.h"
#include "library/life/flora/derive/bones.h"
#include <SMesh.h>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <thread>
#include <tuple>
#include <vector>

class IShaderSource;
class ITextureSource;

namespace plants {

/*
	Plants' meshes, one for each plant (its forest, its id), as a crown or
	whole, at each detail (its leaves' voxels to a block): every plant of
	that id draws the same, from a static buffer. Its quads (flora::mesh)
	are made on worker threads, so asking never stalls a frame: until
	they're made, get() says none. Each is in blocks from the foot's floor,
	coloured its parts' own colours; it's lit and placed where it's drawn.

	A crown is a tree's leaves, twigs and flowers (its wood is the map's),
	its leaves merged into one grid; a small plant is all of it, each leaf
	its own shape.
*/
class Catalogue
{
public:
	struct Opts
	{
		IShaderSource *shaders;
		ITextureSource *textures;
		bool instancing; // the driver draws instances (EVDF_INSTANCING): instanced() is a material
	};
	explicit Catalogue(Opts o);
	~Catalogue();

	enum class Kind : u8 { Crown, Whole };
	// What the worker makes: a plant's quads, its colours (the quads say only which part each is) and its bones
	struct Made
	{
		flora::mesh::Mesh mesh;
		flora::Colours colours;
		std::vector<flora::bones::Bone> bones; // what its quads ride (mesh::Quad::bone)
		aabb3f box{ v3f(0) };                   // round its quads (blocks from its foot's floor)
	};
	// Its mesh if it's made (asked for, if not; meanwhile the one made nearest its detail, if any). `grain`: its voxels
	// to a block, the world's (16, 8, 4, 2, 1: flora::mesh::Leaves::Voxels).
	// `away`: how far off it stands (nodes): the nearest are made first.
	scene::IMesh *get(u32 forest, u32 id, Kind kind, s32 grain, float away);
	// What it was made of, and its mesh, at the made detail nearest `grain` (none if none is): what a bent plant's
	// drawn from, its shared mesh moved by its bones on the GPU
	struct Held
	{
		std::shared_ptr<const Made> made;
		irr_ptr<scene::IMesh> mesh;
	};
	std::optional<Held> held(u32 forest, u32 id, Kind kind, s32 grain) const;
	// The material a bent plant's mesh is drawn with (ShaderFeatures::plant_bones); none if the driver can't
	const video::SMaterial *bent() const { return m_bent ? &*m_bent : nullptr; }
	// The material its buffers are drawn with.
	const video::SMaterial &material() const { return m_material; }
	// The material its buffers are drawn with as instances (IVideoDriver::drawInstanced); none if the driver can't.
	const video::SMaterial *instanced() const { return m_instanced ? &*m_instanced : nullptr; }
	// Makes buffers of what the worker's finished, and lets go of meshes unasked for a while.
	void step(float dtime);
	// Changes each time a mesh is made or let go of (what get() hands out may differ)
	u64 generation() const { return m_generation; }
	size_t size() const { return m_meshes.size(); }

private:
	using Key = std::tuple<u32, u32, Kind, s32>;
	struct Kept
	{
		irr_ptr<scene::SMesh> mesh; // none while it's being made
		std::shared_ptr<const Made> made;
		float idle = 0;             // s since it was last asked for
	};
	void work();
	irr_ptr<scene::SMesh> meshOf(const Made &made) const;
	scene::IMesh *nearest(u32 forest, u32 id, Kind kind, s32 grain);
	Made build(u32 forest, u32 id, Kind kind, s32 grain);
	const flora::Forest &forestOf(u32 seed);

	video::SMaterial m_material;
	std::optional<video::SMaterial> m_instanced;
	std::optional<video::SMaterial> m_bent;
	std::map<Key, Kept> m_meshes;
	// the worker's: what's asked, what's made
	std::mutex m_lock;
	std::condition_variable m_wake;
	u64 m_generation = 0;
	float m_aging = 0; // s since the meshes' idle times were counted on
	std::multimap<float, Key> m_asked; // by when to make it: the coarse first, then the nearest
	std::vector<std::pair<Key, std::shared_ptr<const Made>>> m_made;
	bool m_stopping = false;
	std::set<Key> m_wanted; // asked for and not yet made: the workers make only these
	std::mutex m_forests_lock;
	std::map<u32, std::unique_ptr<flora::Forest>> m_forests; // the workers': by its world's seed (sprig::Sprig::forest)
	std::vector<std::thread> m_workers; // last: they read the rest
};

} // namespace plants
