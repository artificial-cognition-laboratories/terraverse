// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/trace/trace.h"
#include <optional>
#include "src/client/world/frame/budget.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "src/client/views/game/plants/catalogue.h"
#include "src/client/views/game/plants/cells.h"
#include "src/engine/runtime/game/picked/picked.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include "src/client/views/game/shadows/layer.h"
#include "src/client/render/items/wieldmesh.h"
#include "src/client/render/shaders/shader.h"
#include "src/client/render/map/mesh/node_visuals.h"
#include "src/client/render/textures/texturesource.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/system/log.h"
#include <CMeshBuffer.h>

namespace plants {

namespace {

const float FORGET = 20; // s a mesh is kept unasked for
const float GIVE_UP = 2; // s a mesh not yet made is still made unasked for
const float AGE_EVERY = 0.5f; // s between the meshes' idle times counted on
const int WORKERS = 3;   // threads making meshes
const s32 COARSE = 2; // a grain this coarse or coarser is made before finer ones
const s32 FRUIT_GRAIN = 16; // what a fruit's box is worked out at: the finest, how it's seen near (sprint 178)
const float COARSE_FIRST = 1e6f; // nodes: what a coarse one's put ahead by, past any distance
const size_t VERTICES_TAKEN = 400'000; // vertices put on the card a frame at most: uploading many at once stalls the GPU
constexpr u64 TAKE_MOST_US = 4000; // the frame's slack they may take, at most
constexpr size_t PUT_EACH_BYTES = 2u << 20; // written to the card at a time: ~0.7 ms
const size_t MOST = 65532; // vertices a buffer holds (16-bit indices)
// a crown's finest voxels to a block (sprint 140): at sixteenths its twigs were most of a near tree's million vertices,
// and eighths look as well from a step back; small plants, seen close, keep sixteenths
const s32 CROWN_FINEST = 8;
// and a crown made past this many vertices is made a grain coarser (a rainforest giant's at eighths was 720 k)
const size_t CROWN_MOST = 100'000;

s32 capped(Catalogue::Kind kind, s32 grain) { return kind == Catalogue::Kind::Crown ? std::min(grain, CROWN_FINEST) : grain; }


} // namespace

Catalogue::Catalogue(Opts o) :
	m_driver(o.driver),
	m_gaps(o.leaf_gaps),
	m_forests(o.species)
{
	for (int k = 0; k < WORKERS; k++)
		m_workers.emplace_back([this] { work(); });
	m_material.setTexture(0, o.textures->getTextureForMesh("[fill:1x1:#ffffff"));
	// a leaf's pattern, its holes seen through (ShaderFeatures::leaf_texture): what's between them nearest, repeating
	m_material.setTexture(2, o.textures->getTextureForMesh(LEAF_TEXTURE));
	m_material.TextureLayers[2].MinFilter = video::ETMINF_NEAREST_MIPMAP_NEAREST; // (the shader reads its finest level only)
	m_material.TextureLayers[2].MagFilter = video::ETMAGF_NEAREST;
	m_material.TextureLayers[2].TextureWrapU = video::ETC_REPEAT;
	m_material.TextureLayers[2].TextureWrapV = video::ETC_REPEAT;
	m_material.BackfaceCulling = true;
	m_material.FogEnable = true;
	{
		ShaderFeatures plain;
		plain.leaf_texture = true;
		const u32 shader = o.shaders->getShader("object_shader", alpha_mode_to_material_type(ALPHAMODE_OPAQUE), NDT_NORMAL, plain);
		m_material.MaterialType = o.shaders->getShaderInfo(shader).material;
	}
	if (o.driver->queryFeature(video::EVDF_INSTANCING)) {
		ShaderFeatures features;
		features.instancing = true;
		features.foliage = true;
		features.leaf_texture = true;
		m_instanced = m_material;
		const u32 shader = o.shaders->getShader("object_shader", alpha_mode_to_material_type(ALPHAMODE_OPAQUE), NDT_NORMAL, features);
		m_instanced->MaterialType = o.shaders->getShaderInfo(shader).material;
		// (a bent plant: its shared mesh, each vertex moved by its bone's pose, read from a texture in slot 1)
		ShaderFeatures bones;
		bones.plant_bones = true;
		bones.foliage = true;
		bones.leaf_texture = true;
		m_bent = m_material;
		const u32 bent = o.shaders->getShader("object_shader", alpha_mode_to_material_type(ALPHAMODE_OPAQUE), NDT_NORMAL, bones);
		m_bent->MaterialType = o.shaders->getShaderInfo(bent).material;
	}
}

void Catalogue::shadow(const shadows::Maps &maps)
{
	shadows::layer(m_material, maps);
	for (std::optional<video::SMaterial> *m : { &m_instanced, &m_bent })
		if (*m)
			shadows::layer(**m, maps);
}

Catalogue::~Catalogue()
{
	{
		std::lock_guard<std::mutex> hold(m_lock);
		m_stopping = true;
	}
	m_wake.notify_all();
	for (std::thread &w : m_workers)
		w.join();
}

scene::IMesh *Catalogue::get(u32 forest, u32 id, Kind kind, s32 grain, float away, const std::string &picked)
{
	grain = capped(kind, grain);
	const Key key(forest, id, kind, picked, grain);
	const auto found = m_meshes.find(key);
	if (found != m_meshes.end()) {
		found->second.idle = 0;
		if (found->second.mesh)
			return found->second.mesh.get();
	} else {
		m_meshes.emplace(key, Kept{});
		{
			// (the coarse first: they're quick, and a plant waiting for one is drawn meanwhile at a finer, dearer one;
			// then the nearest, or the tree beside you waited behind ones far off)
			std::lock_guard<std::mutex> hold(m_lock);
			m_wanted.insert(key);
			m_asked.emplace(grain <= COARSE ? away - COARSE_FIRST : away, key);
		}
		m_wake.notify_one();
	}
	// (one picked, until it's made: as it was, its fruit still on it, rather than nothing)
	scene::IMesh *mesh = nearest(forest, id, kind, picked, grain);
	return mesh || picked.empty() ? mesh : nearest(forest, id, kind, "", grain);
}

// While a plant's mesh at one detail is made, the one made at the detail nearest it: never nothing where there was
// something (a plant changing detail would blink out).
scene::IMesh *Catalogue::nearest(u32 forest, u32 id, Kind kind, const std::string &picked, s32 grain)
{
	Kept *best = nullptr;
	s32 off = 0;
	for (auto it = m_meshes.lower_bound(Key(forest, id, kind, picked, INT32_MIN));
			it != m_meshes.end() && std::get<0>(it->first) == forest && std::get<1>(it->first) == id && std::get<2>(it->first) == kind &&
			std::get<3>(it->first) == picked;
			++it) {
		// (of two as near, the coarser: it's what's cheaper to draw)
		const s32 by = std::abs(std::get<4>(it->first) - grain) * 2 + (std::get<4>(it->first) > grain ? 1 : 0);
		if (it->second.mesh && (!best || by < off)) {
			best = &it->second;
			off = by;
		}
	}
	if (!best)
		return nullptr;
	best->idle = 0;
	return best->mesh.get();
}

std::optional<Catalogue::Held> Catalogue::held(u32 forest, u32 id, Kind kind, s32 grain, const std::string &picked) const
{
	grain = capped(kind, grain);
	const Kept *best = nullptr;
	s32 off = 0;
	for (auto it = m_meshes.lower_bound(Key(forest, id, kind, picked, INT32_MIN));
			it != m_meshes.end() && std::get<0>(it->first) == forest && std::get<1>(it->first) == id && std::get<2>(it->first) == kind &&
			std::get<3>(it->first) == picked;
			++it) {
		const s32 by = std::abs(std::get<4>(it->first) - grain);
		if (it->second.mesh && it->second.made && (!best || by < off)) {
			best = &it->second;
			off = by;
		}
	}
	if (!best)
		return std::nullopt;
	Held held{ best->made, {} };
	held.mesh.grab(best->mesh.get());
	return held;
}

const NearHeld *Catalogue::near(const scene::IMesh *mesh) const
{
	const auto it = m_near.find(mesh);
	return it == m_near.end() ? nullptr : it->second;
}

void Catalogue::step(float dtime, frame::Budget &budget)
{
	// what's made taken in, each put on the card: as the frame's slack allows (sprint 138), a few MB at a time (139: a
	// crown's 770 k vertices written at once was 10 ms), and never past so many vertices a frame
	static const std::string TAKING = "plant meshes";
	frame::Slice slice = budget.slice(TAKING, TAKE_MOST_US);
	size_t vertices = 0, taken = 0;
	std::optional<trace::Zone> taking;
	static const u32 TAKING_ZONE = trace::intern("Plants: meshes taken");
	taking.emplace(TAKING_ZONE);
	while (vertices < VERTICES_TAKEN && slice.more()) {
		if (!m_putting) {
			Ready ready;
			{
				std::lock_guard<std::mutex> hold(m_lock);
				if (m_made.empty())
					break;
				ready = std::move(m_made.front());
				m_made.erase(m_made.begin());
			}
			if (!m_meshes.count(ready.key))
				continue; // (let go of meanwhile)
			taken++;
			// (its colour's from its vertices: the texture's one colour, so none of its coordinates kept)
			NearHeld::Putting put = ready.packed ? NearHeld::room(m_driver, *ready.mesh, *ready.packed) : NearHeld::Putting{};
			m_putting.emplace(Putting{ std::move(ready), std::move(put) });
		}
		Putting &p = *m_putting;
		if (p.put.held) {
			TF_ZONE("Plants: mesh on the card");
			const NearHeld::Wrote wrote = NearHeld::write(p.put, *p.ready.mesh, *p.ready.packed, PUT_EACH_BYTES);
			vertices += wrote.vertices;
			if (!wrote.done)
				continue;
		}
		adopt(std::move(p.ready), std::move(p.put.held));
		m_putting.reset();
	}
	taking.reset();
	trace::count("Plants: meshes made [#]", (double)taken, trace::Fold::Sum);
	trace::count("Plants: vertices taken [#]", (double)vertices, trace::Fold::Sum);
	// (aged twice a second, not each frame: thousands of meshes walked each frame were a share of the main thread's)
	m_aging += dtime;
	if (m_aging < AGE_EVERY)
		return;
	const float aged = m_aging;
	m_aging = 0;
	TF_ZONE("Plants: meshes aged");
	std::vector<Key> unwanted;
	for (auto it = m_meshes.begin(); it != m_meshes.end();) {
		it->second.idle += aged;
		// a made one's let go of unasked for a while; one still being made, unasked for a moment (it was for a plant
		// passed by): the workers skip it, or they fall behind and plants near wait on ones long gone
		if (it->second.idle > (it->second.mesh ? FORGET : GIVE_UP)) {
			if (!it->second.mesh)
				unwanted.push_back(it->first);
			else
				m_generation++;
			if (it->second.mesh)
				m_near.erase(it->second.mesh.get());
			it = m_meshes.erase(it);
		} else
			++it;
	}
	if (!unwanted.empty()) {
		std::lock_guard<std::mutex> hold(m_lock);
		for (const Key &k : unwanted)
			m_wanted.erase(k);
	}
	std::lock_guard<std::mutex> hold(m_lock);
	trace::count("Plants: meshes waiting [#]", (double)m_wanted.size(), trace::Fold::Last);
}

// A mesh made, and on the card (none: it can't be drawn from the arena), in place of what was kept for it
void Catalogue::adopt(Ready ready, std::shared_ptr<const NearHeld> near)
{
	const auto found = m_meshes.find(ready.key);
	if (found == m_meshes.end())
		return; // (let go of meanwhile)
	Kept &kept = found->second;
	if (kept.mesh)
		m_near.erase(kept.mesh.get());
	kept.mesh = std::move(ready.mesh);
	kept.near = std::move(near);
	if (kept.near)
		m_near[kept.mesh.get()] = kept.near.get();
	m_generation++;
	kept.made = std::move(ready.made);
}

void Catalogue::work()
{
	trace::nameThread("Plant meshes");
	terragen::background(); // the frame's thread first
	for (;;) {
		Key key;
		{
			std::unique_lock<std::mutex> hold(m_lock);
			m_wake.wait(hold, [this] { return m_stopping || !m_asked.empty(); });
			if (m_stopping)
				return;
			key = m_asked.begin()->second;
			m_asked.erase(m_asked.begin());
			if (!m_wanted.count(key))
				continue; // (no longer asked for)
		}
		const auto [forest, id, kind, picked, grain] = key;
		std::shared_ptr<const Made> mesh;
		try {
			TF_ZONE("Plant mesh");
			mesh = std::make_shared<const Made>(build(forest, id, kind, picked, grain));
			// (each mesh's size, by kind: how heavy a plant is to make and to draw)
			trace::count(kind == Kind::Crown ? "Plant mesh: crown quads [#]" : kind == Kind::Tuft ? "Plant mesh: tuft quads [#]" : "Plant mesh: small plant quads [#]",
					(double)mesh->mesh.quads.size(), trace::Fold::Max);
		} catch (const std::exception &e) {
			// (a plant that can't be made is drawn as none, and said so)
			errorstream << "plants: plant " << id << " of forest " << forest << " couldn't be meshed: " << e.what() << std::endl;
			mesh = std::make_shared<const Made>();
		}
		// its buffers and packed vertices too, here: on the main thread a crown's million vertices were 100–200 ms
		Ready ready{ key, mesh, meshOf(*mesh), std::nullopt };
		if (m_instanced)
			// (its leaf mark kept, its y: ShaderFeatures::leaf_texture; its bone, its x, dropped: past 16 it can't be
			// packed, and a crown that isn't wasn't drawn)
			ready.packed = NearHeld::pack(*ready.mesh, NearHeld::Coords::Marked);
		std::lock_guard<std::mutex> hold(m_lock);
		m_wanted.erase(key);
		m_made.push_back(std::move(ready));
	}
}

// Its quads as static buffers, a vertex's colour its part's (the object shader shades by normal and lights by the material).
irr_ptr<scene::SMesh> Catalogue::meshOf(const Made &made) const
{
	auto mesh = make_irr<scene::SMesh>();
	irr_ptr<scene::SMeshBuffer> buf;
	for (const flora::mesh::Quad &f : made.mesh.quads) {
		if (!buf || buf->getVertexCount() + 4 > MOST) {
			if (buf)
				mesh->addMeshBuffer(buf.get());
			buf = make_irr<scene::SMeshBuffer>();
			buf->Material = m_material;
		}
		const u32 base = flora::colourOf(f.part, made.colours);
		// each corner painted (flora's paint: flecks, youth, twigs, moss), in the sky the plant itself leaves it
		// (flora's shade: a crown lit on top, dark under)
		const auto shaded = [&](int k) {
			const u32 rgb = flora::mesh::paint::corner(f, k, base);
			const f32 s = f.shade[k];
			return video::SColor(255, (u32)(((rgb >> 16) & 255) * s), (u32)(((rgb >> 8) & 255) * s), (u32)((rgb & 255) * s));
		};
		const v3f normal(f.normal[0], f.normal[1], f.normal[2]);
		// (its bone in the texture coordinate's x: what a bent plant's moved by, ShaderFeatures::plant_bones; its
		// texture's a single colour, so it reads the same wherever it's sampled)
		// (and its y 1 for a leaf: drawn through a leaf's pattern, ShaderFeatures::leaf_texture)
		const v2f bone((float)f.bone, f.part == flora::Part::Leaf ? 1.f : 0.f);
		// (wound as the map's quads are: front where the normal points)
		v3f q[4];
		video::SColor c[4];
		for (int k = 0; k < 4; k++) {
			q[k] = v3f(f.corner[k][0], f.corner[k][1], f.corner[k][2]);
			c[k] = shaded(k);
		}
		if ((q[1] - q[0]).crossProduct(q[3] - q[0]).dotProduct(normal) < 0) {
			std::swap(q[1], q[3]);
			std::swap(c[1], c[3]);
		}
		const video::S3DVertex v[4] = {
			{ q[0], normal, c[0], bone }, { q[1], normal, c[1], bone },
			{ q[2], normal, c[2], bone }, { q[3], normal, c[3], bone },
		};
		static const u16 QUAD[6] = { 0, 1, 2, 2, 3, 0 };
		buf->append(v, 4, QUAD, 6);
	}
	if (buf)
		mesh->addMeshBuffer(buf.get());
	mesh->recalculateBoundingBox();
	mesh->setHardwareMappingHint(scene::EHM_STATIC);
	return mesh;
}

// A plant's quads: a crown (its wood the map's, its leaves one grid) or the whole of a small one.
Catalogue::Made Catalogue::build(u32 forest, u32 id, Kind kind, const std::string &gone, s32 grain)
{
	const flora::Forest *f = &m_forests.of(forest);
	if (kind == Kind::Tuft) { // (made for its box: cells::tuftOf)
		const cells::TuftKey k = cells::tuftOf(id);
		return boxed({ flora::tuft::build(f->traitsOf(k.id), k.id, grain, { .across = k.across, .height = k.height }),
			f->traitsOf(k.id).colours, {} });
	}
	// the world's voxels at the grain asked for, a crown's wood the map's but for what's thinner than a node
	flora::mesh::Opts opts;
	opts.leaves = flora::mesh::Leaves::Voxels;
	opts.leaf_grain = grain;
	opts.wood = kind == Kind::Crown ? flora::mesh::Wood::Thin : flora::mesh::Wood::All;
	opts.leaved = kind != Kind::Crown; // (a tree's leaves are the map's, 2026-12-24: terra_leaves.h)
	opts.picked = picked::read(gone);
	// (every grain, 2026-12-24: the far ones were made solid against moiré, and lost being seen through; their moiré
	// is a level of detail's to fix, later)
	opts.gaps = m_gaps;
	std::shared_ptr<const flora::Graph> graph;
	{
		TF_ZONE("Plant mesh: grown");
		graph = f->graph(id);
	}
	TF_ZONE("Plant mesh: voxels");
	Made out{ flora::mesh::build(*graph, opts), f->traitsOf(id).colours, flora::bones::of(*graph) };
	out.firm = firmness(f->traitsOf(id));
	for (const flora::mesh::fruits::Box &b : flora::mesh::fruits::boxes(*graph, flora::bones::Finder(*graph), FRUIT_GRAIN))
		out.fruits.emplace_back(v3f(b.least[0], b.least[1], b.least[2]), v3f(b.most[0], b.most[1], b.most[2]));
	while (kind == Kind::Crown && out.mesh.quads.size() * 4 > CROWN_MOST && opts.leaf_grain > 1) {
		opts.leaf_grain /= 2;
		out.mesh = flora::mesh::build(*graph, opts);
	}
	// (a small plant fitted to a block, as a tuft is: stood in its cell, cells.h, it's that size and never past it)
	return boxed(kind == Kind::Whole ? fitted(std::move(out)) : std::move(out));
}

// How hard a plant's middle pushes: woody, it's stems a body can't pass; soft, leaves it leans through
float Catalogue::firmness(const flora::Traits &t)
{
	const float woody = t.gene(flora::Gene::Woody) / 65536.f; // (a fix: 16 bits under the point)
	return woody >= WOODY ? 1.f : SOFT;
}

// It with the box round its quads
Catalogue::Made Catalogue::fitted(Made made)
{
	// a block across exactly, centred on its foot, its widest way (the other kept in proportion), and a block tall: placed
	// (plants::cells), it's its cell across and its height (whole quarters) tall, so it fills that box and never leaves it
	float lo[3] = { 1e9f, 1e9f, 1e9f }, hi[3] = { -1e9f, -1e9f, -1e9f };
	for (const flora::mesh::Quad &q : made.mesh.quads)
		for (const auto &c : q.corner)
			for (int a = 0; a < 3; a++) {
				lo[a] = std::min(lo[a], c[a]);
				hi[a] = std::max(hi[a], c[a]);
			}
	const float across = std::max(hi[0] - lo[0], hi[2] - lo[2]);
	if (across <= 0 || hi[1] <= 0)
		return made;
	const float mid[3] = { (lo[0] + hi[0]) / 2, 0, (lo[2] + hi[2]) / 2 };
	const float k[3] = { 1 / across, 1 / hi[1], 1 / across };
	const auto fit = [&](auto &p) {
		for (int a = 0; a < 3; a++)
			p[a] = (p[a] - mid[a]) * k[a];
	};
	for (flora::mesh::Quad &q : made.mesh.quads)
		for (auto &c : q.corner)
			fit(c);
	// what's measured on it with it: its fruit, and its bones' shape (what they weigh and how stiff they are kept)
	for (aabb3f &f : made.fruits) {
		float a[3] = { f.MinEdge.X, f.MinEdge.Y, f.MinEdge.Z }, b[3] = { f.MaxEdge.X, f.MaxEdge.Y, f.MaxEdge.Z };
		fit(a);
		fit(b);
		f = aabb3f(v3f(a[0], a[1], a[2]), v3f(b[0], b[1], b[2]));
	}
	const float most = std::max(k[0], k[1]);
	for (flora::bones::Bone &b : made.bones) {
		fit(b.pivot);
		fit(b.tip);
		fit(b.leaves);
		b.half *= k[0];
		b.reach *= most;
		b.leaf_radius *= most;
	}
	return made;
}

Catalogue::Made Catalogue::boxed(Made made)
{
	bool first = true;
	for (const flora::mesh::Quad &q : made.mesh.quads)
		for (const auto &c : q.corner) {
			const v3f p(c[0], c[1], c[2]);
			if (first)
				made.box.reset(p);
			else
				made.box.addInternalPoint(p);
			first = false;
		}
	return made;
}

} // namespace plants
