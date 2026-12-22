// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "irr_ptr.h"
#include "src/client/render/map/mesh/near_held.h"
#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/client/views/game/shadows/layer.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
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
#include <unordered_map>
#include <vector>

class IShaderSource;
class ITextureSource;

namespace frame { class Budget; }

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
		video::IVideoDriver *driver; // instanced() is a material where it draws instances; meshes kept in its near arena too
		std::shared_ptr<const flora::Table> species; // the world's plant species (sprint 176: the horizon's)
		float leaf_gaps; // the share of leaf voxels left out at the near grains (GAPPED and finer): seen through
	};
	explicit Catalogue(Opts o);
	~Catalogue();

	// a tree's crown, a small plant whole, or one tuft of a grass's sward (sprint 170: flora::tuft; the plant's id its
	// sward's, which of a few tufts its seed)
	enum class Kind : u8 { Crown, Whole, Tuft };
	// What the worker makes: a plant's quads, its colours (the quads say only which part each is) and its bones
	struct Made
	{
		flora::mesh::Mesh mesh;
		flora::Colours colours;
		std::vector<flora::bones::Bone> bones; // what its quads ride (mesh::Quad::bone)
		aabb3f box{ v3f(0) };                   // round its quads (blocks from its foot's floor)
		// How hard its middle pushes a body, 0..1: wood's all of it, a soft plant's (a banana's, a fern's) a little,
		// so it's leant through, never a wall (sprint 178)
		float firm = 1;
		std::vector<aabb3f> fruits;             // round each of its fruit, picked or not (flora::Graph::fruits; the same
		                                        // space): what's aimed at to pick one (sprint 178)
	};
	// Its mesh if it's made (asked for, if not; meanwhile the one made nearest its detail, if any). `grain`: its voxels
	// to a block, the world's (16, 8, 4, 2, 1: flora::mesh::Leaves::Voxels).
	// `away`: how far off it stands (nodes): the nearest are made first.
	// `picked`: its fruit picked (picked::text), drawn without them: a plant of its own, made apart (sprint 178)
	scene::IMesh *get(u32 forest, u32 id, Kind kind, s32 grain, float away, const std::string &picked = "");
	// What it was made of, and its mesh, at the made detail nearest `grain` (none if none is): what a bent plant's
	// drawn from, its shared mesh moved by its bones on the GPU
	struct Held
	{
		std::shared_ptr<const Made> made;
		irr_ptr<scene::IMesh> mesh;
	};
	std::optional<Held> held(u32 forest, u32 id, Kind kind, s32 grain, const std::string &picked = "") const;
	// The material a bent plant's mesh is drawn with (ShaderFeatures::plant_bones); none if the driver can't
	const video::SMaterial *bent() const { return m_bent ? &*m_bent : nullptr; }
	// The material its buffers are drawn with.
	const video::SMaterial &material() const { return m_material; }
	// The material its buffers are drawn with as instances (IVideoDriver::drawInstanced); none if the driver can't.
	const video::SMaterial *instanced() const { return m_instanced ? &*m_instanced : nullptr; }
	// The shadows' maps put on its materials (none: shadows off), so a plant's shade is read where it is (sprint
	// 160: unset, a plant's shader read an empty layer as full shade), and the canopy over it (sprint 162)
	void shadow(const shadows::Maps &maps);
	// A mesh get() handed out, as it's kept in the driver's near arena (drawn with instanced() by drawNear); none if
	// it isn't, or it's been let go of.
	const NearHeld *near(const scene::IMesh *mesh) const;
	// Makes buffers of what the worker's finished, and lets go of meshes unasked for a while.
	void step(float dtime, frame::Budget &budget);
	// Changes each time a mesh is made or let go of (what get() hands out may differ)
	u64 generation() const { return m_generation; }
	size_t size() const { return m_meshes.size(); }

private:
	using Key = std::tuple<u32, u32, Kind, std::string, s32>; // forest, id, kind, picked, grain
	struct Kept
	{
		irr_ptr<scene::SMesh> mesh; // none while it's being made
		std::shared_ptr<const NearHeld> near; // the mesh in the near arena, if it can be
		std::shared_ptr<const Made> made;
		float idle = 0;             // s since it was last asked for
	};
	void work();
	irr_ptr<scene::SMesh> meshOf(const Made &made) const;
	scene::IMesh *nearest(u32 forest, u32 id, Kind kind, const std::string &picked, s32 grain);
	Made build(u32 forest, u32 id, Kind kind, const std::string &gone, s32 grain);
	// A tuft made to fit a block (2026-12-22): its widest or tallest a block, its foot where it was, so the grass is laid
	// in cells of a block, a half or a quarter (sward::Lay) at their size, none overlapping the next
	static Made fitted(Made made);
	static Made boxed(Made made);
	static float firmness(const flora::Traits &t);
	static constexpr s32 GAPPED = 8; // the coarsest grain its leaves are gapped at
	static constexpr const char *LEAF_TEXTURE = "tf_goodvibes_oak_leaves.png"; // a crown's leaves' pattern (Good Vibes, CC BY 4.0)
	static constexpr float WOODY = 0.5f; // the Woody gene from which a plant's stems are a wall
	static constexpr float SOFT = 0.15f; // a soft plant's push, of a woody one's: leant through

	video::SMaterial m_material;
	std::optional<video::SMaterial> m_instanced;
	std::optional<video::SMaterial> m_bent;
	std::map<Key, Kept> m_meshes;
	video::IVideoDriver *m_driver;
	std::unordered_map<const scene::IMesh *, const NearHeld *> m_near; // (each a Kept's)
	// the worker's: what's asked, what's made
	std::mutex m_lock;
	std::condition_variable m_wake;
	u64 m_generation = 0;
	float m_aging = 0; // s since the meshes' idle times were counted on
	std::multimap<float, Key> m_asked; // by when to make it: the coarse first, then the nearest
	// a mesh the workers have made: what it was made of, its buffers, and its vertices packed for the arena (all but
	// putting it on the card, which is the main thread's)
	struct Ready
	{
		Key key;
		std::shared_ptr<const Made> made;
		irr_ptr<scene::SMesh> mesh;
		std::optional<NearHeld::Packed> packed;
	};
	std::vector<Ready> m_made;
	// the one being put on the card, a share a frame (NearHeld::Putting): the main thread's
	struct Putting
	{
		Ready ready;
		NearHeld::Putting put;
	};
	std::optional<Putting> m_putting;
	void adopt(Ready ready, std::shared_ptr<const NearHeld> near);
	bool m_stopping = false;
	std::set<Key> m_wanted; // asked for and not yet made: the workers make only these
	float m_gaps; // Opts::leaf_gaps
	flora::Forests m_forests; // the workers': by its world's seed (sprig::Sprig::forest)
public:
	// Its forests, which any thread may read (a small plant's size, its cell: cells.h)
	const flora::Forests &forests() const { return m_forests; }
private:
	std::vector<std::thread> m_workers; // last: they read the rest
};

} // namespace plants
