// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/gpu_draw.h"
#include "src/client/views/game/plants/found.h"
#include "src/client/render/map/mesh/near_held.h"
#include "src/client/render/shaders/shader.h"
#include "src/client/views/game/shadows/layer.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "library/platform/trace/trace.h"
#include <optional>
#include <IVideoDriver.h>
#include <SViewFrustum.h>
#include <algorithm>
#include <cstring>

namespace plants {

namespace {

constexpr int LEVELS = 5; // details, finest first: 16 voxels a node down to 1
constexpr auto ASK_EVERY = std::chrono::milliseconds(250);
constexpr auto READ_GIVE_UP = std::chrono::seconds(2); // an ask not read back by then is asked again
constexpr u32 NONE = 0xFFFFFFFFu;
const v3s16 NO_BLOCK(S16_MIN, S16_MIN, S16_MIN);
// the near crowns' vertices a frame, past which they're drawn a grain coarser (the shader's load, sprint 140); as
// indices, six a quad's four vertices
constexpr f32 CROWN_BUDGET = 8'000'000 * 1.5f;
// The sun's look (sprint 160): a shadow needs no leaf, so no finer than 4 voxels a node (a giant's crown 140k quads,
// not 2.4M), and small plants only this near (nodes): a fern's shadow is its own ground's
constexpr int SHADOW_LEAST = 2;
constexpr float SHADOW_WHOLE = 24;

} // namespace

// As the shader's (plants_cull): std430
struct GpuDraw::Plant
{
	f32 local[16];
	u32 block, species, light, flags;
};
struct GpuDraw::Species
{
	f32 ball[4];
	u32 mesh[LEVELS];
	u32 pad[3];
};

GpuDraw::GpuDraw(Opts o) :
	o(o),
	m_program(o.driver->addCompute(readShaderFile("plants_cull", "opengl_compute.glsl").c_str())),
	m_eye({ /*driver*/ o.driver, /*program*/ m_program }),
	m_sun({ /*driver*/ o.driver, /*program*/ m_program })
{
	static_assert(sizeof(Plant) == 80 && sizeof(Species) == 48, "as the shader's");
}

GpuDraw::~GpuDraw()
{
	for (GpuBuffer *b : { &m_plants, &m_blocks, &m_species, &m_meshes, &m_hidden, &m_wanted })
		b->free(o.driver);
	o.driver->removeCompute(m_program);
}

void GpuDraw::draw(const Frame &f)
{
	if (f.found.generation() != m_found)
		upload(f);
	if (!m_spans.taken())
		return;
	place(f);
	// what the plants want (the shader's picks: each species' details, and their nearest), asked a few times a second
	// and read back a frame or two later, never waited for (sprint 138: worked out on the CPU, every plant, it was a
	// spike); the catalogue's meshes looked up again whenever it's changed (a mesh let go of and another made where it
	// was mustn't be drawn for it)
	const auto now = std::chrono::steady_clock::now();
	if (m_reading && read())
		m_catalogue = ~0ull;
	const bool asking = (!m_reading || now - m_asked >= READ_GIVE_UP) && (now - m_asked >= ASK_EVERY || m_needed_stale);
	if (asking) {
		m_asked = now;
		m_needed_stale = false;
	}
	// (and whenever there's a species the table hasn't: the shader read past its end, what was there as a mesh's count of
	// buffers, and the GPU hung: every picture after was garbage, 2026-12-03)
	if (o.catalogue.generation() != m_catalogue || m_species_mesh.size() != m_species_key.size()) {
		m_catalogue = o.catalogue.generation();
		resolve();
		TF_ZONE("Plants: table");
		table();
	}
	if (m_eye.empty() && !asking)
		return;
	hide(f.bent);
	m_wanted.ensure(o.driver, (std::max<size_t>(m_species_key.size(), 1) * LEVELS + m_blocks_at.size()) * sizeof(u32));
	m_pixels = f.sight.pixels / f.sight.scale;
	m_whole_most = f.whole_most;
	m_eye_at = f.eye;
	std::array<core::plane3df, 6> planes;
	for (int k = 0; k < scene::SViewFrustum::VF_PLANE_COUNT; k++)
		planes[k] = f.frustum.planes[k];
	TF_ZONE("Plants: chosen and drawn");
	m_eye.run(shared(), { /*eye*/ f.eye, /*centre*/ f.eye, /*whole_most*/ f.whole_most, /*pixels*/ m_pixels,
			/*range*/ f.range, /*planes*/ planes, /*asking*/ asking, /*least*/ 0, /*budget*/ CROWN_BUDGET,
			/*following*/ nullptr });
	if (asking) {
		o.driver->beginReadGpuBuffer(m_wanted.id);
		m_reading = true;
		m_wanted_kinds = (u32)m_species_key.size();
		// (which block each slot held, and as it was, when asked: by the answer a slot may hold another)
		m_asked_blocks.clear();
		for (const v3s16 &bp : m_blocks_at) {
			const auto it = m_held.find(bp);
			m_asked_blocks.push_back({ bp, it == m_held.end() ? 0 : it->second.changed });
		}
	}
	m_eye.draw(*o.catalogue.instanced());
	trace::count("Plants: on the GPU [#]", (double)m_spans.taken(), trace::Fold::Last);
	trace::count("Plants: GPU slots [#]", (double)m_slots.size(), trace::Fold::Last);
	trace::count("Plants: species × details needed [#]", (double)m_needed.size(), trace::Fold::Last);
	const video::IVideoDriver::SNearHeld arena = o.driver->nearHeld();
	trace::count("Near arena: on the card [MB]", arena.bytes / 1e6, trace::Fold::Last);
	trace::count("Near arena: used [MB]", arena.used / 1e6, trace::Fold::Last);
	trace::count("Plants: meshes drawn [#]", (double)m_mesh_list.size(), trace::Fold::Last);
}

void GpuDraw::cast(const Cast &c)
{
	if (!m_spans.taken() || m_sun.empty())
		return;
	TF_ZONE("Plants: cast");
	// each crown cast as it's drawn (its detail by the eye's distance, coarsened as the eye's are), no finer than
	// SHADOW_LEAST; only what's cast is the shadow map's, round its centre (sprint 174)
	m_sun.run(shared(), { /*eye*/ m_eye_at, /*centre*/ c.centre, /*whole_most*/ std::min(m_whole_most, SHADOW_WHOLE),
			/*pixels*/ m_pixels, /*range*/ c.reach / BS, /*planes*/ std::nullopt, /*asking*/ false, /*least*/ SHADOW_LEAST,
			/*budget*/ CROWN_BUDGET * 4, /*following*/ &m_eye });
	video::SMaterial depth = *o.catalogue.instanced();
	depth.MaterialType = c.depth;
	// (never the shadow map it's drawing: bound, it's read while it's made, and the sun's map came out garbage)
	shadows::layer(depth, {});
	// (their far sides, as the map's blocks: a crown's a closed shell of voxels, and its near side, drawn, shaded itself)
	depth.BackfaceCulling = false;
	depth.FrontfaceCulling = true;
	m_sun.draw(depth);
}

void GpuDraw::again(video::E_MATERIAL_TYPE type)
{
	if (!m_spans.taken() || m_sun.empty())
		return;
	TF_ZONE("Plants: again");
	video::SMaterial material = *o.catalogue.instanced();
	material.MaterialType = type;
	shadows::layer(material, {}); // (the canopy's map's being drawn)
	material.BackfaceCulling = false;
	material.FrontfaceCulling = false;
	m_sun.draw(material);
}

// Where each block's drawn this frame (one not drawn: its plants far off, culled)
void GpuDraw::place(const Frame &f)
{
	TF_ZONE("Plants: blocks placed");
	std::vector<core::matrix4> worlds(m_blocks_at.size());
	for (size_t b = 0; b < m_blocks_at.size(); b++) {
		if (m_blocks_at[b] == NO_BLOCK)
			worlds[b].setTranslation(v3f(1e9f));
		else if (const std::optional<core::matrix4> w = Found::blockWorld(m_blocks_at[b], f.map, f.offset))
			worlds[b] = *w;
		else
			worlds[b].setTranslation(v3f(1e9f));
	}
	m_blocks.ensure(o.driver, worlds.size() * sizeof(core::matrix4));
	o.driver->writeGpuBuffer(m_blocks.id, 0, worlds.data(), worlds.size() * sizeof(core::matrix4));
}

// The plants being bent (Touch draws them), left out
void GpuDraw::hide(const std::vector<v3s16> &bent)
{
	std::vector<u32> hidden;
	for (const v3s16 &foot : bent)
		if (const auto it = m_held.find(getNodeBlockPos(foot)); it != m_held.end())
			for (u32 i = it->second.first; i < it->second.first + it->second.count; i++)
				if (m_feet[i] == foot)
					hidden.push_back(i);
	m_hidden.ensure(o.driver, std::max<size_t>(hidden.size(), 1) * sizeof(u32));
	o.driver->writeGpuBuffer(m_hidden.id, 0, hidden.data(), hidden.size() * sizeof(u32));
	m_hidden_count = (u32)hidden.size();
}

// What's found, written to the GPU: each block whose plants changed held again, each let go freed; the slots written
void GpuDraw::upload(const Frame &f)
{
	TF_ZONE("Plants: upload");
	m_found = f.found.generation();
	std::vector<v3s16> gone;
	for (const auto &[bp, held] : m_held)
		if (!f.found.block(bp))
			gone.push_back(bp);
	for (const v3s16 &bp : gone)
		release(bp);
	f.found.eachBlock([&](v3s16 bp, const std::vector<Standing> &standing, u64 changed) {
		const auto it = m_held.find(bp);
		if (it == m_held.end() ? !standing.empty() : it->second.changed != changed)
			hold(bp, standing, changed);
	});
	TF_ZONE("Plants: upload, written");
	m_plants.ensure(o.driver, std::max<size_t>(m_slots.size(), 1) * sizeof(Plant));
	o.driver->writeGpuBuffer(m_plants.id, 0, m_slots.data(), m_slots.size() * sizeof(Plant));
	m_needed_stale = true; // (asked again: other blocks, other plants)
}

// A block's plants held anew: its old span given back, a new one taken and filled
void GpuDraw::hold(v3s16 bp, const std::vector<Standing> &standing, u64 changed)
{
	release(bp);
	if (standing.empty())
		return;
	u32 slot;
	if (!m_free_blocks.empty()) {
		slot = m_free_blocks.back();
		m_free_blocks.pop_back();
		m_blocks_at[slot] = bp;
	} else {
		slot = (u32)m_blocks_at.size();
		m_blocks_at.push_back(bp);
	}
	const u32 first = m_spans.take((u32)standing.size());
	if (m_spans.end() > m_slots.size()) {
		Plant none{};
		none.species = NONE;
		m_slots.resize(m_spans.end(), none);
		m_feet.resize(m_spans.end());
	}
	Held &held = m_held[bp] = Held{ first, (u32)standing.size(), slot, changed, {} };
	std::vector<u32> &kinds = held.kinds;
	// (a block's plants are mostly a few species: each looked up only when it changes)
	std::optional<Key> last_species;
	u32 species = 0;
	for (u32 k = 0; k < standing.size(); k++) {
		const Standing &p = standing[k];
		// (a plant picked from is one of its own: drawn without what's gone, sprint 178)
		Key key(p.sprig.forest, p.sprig.id, p.sprig.crown() ? Catalogue::Kind::Crown : Catalogue::Kind::Whole, p.picked);
		if (key != last_species) {
			last_species = key;
			auto [s, new_species] = m_species_of.try_emplace(key, (u32)m_species_key.size());
			if (new_species) {
				m_species_key.push_back(key);
				m_species_mesh.push_back({});
			}
			species = s->second;
		}
		if (std::find(kinds.begin(), kinds.end(), species) == kinds.end())
			kinds.push_back(species);
		Plant &out = m_slots[first + k];
		std::memcpy(out.local, p.local.pointer(), sizeof(out.local));
		out.block = slot;
		out.species = species;
		out.light = p.light.color;
		out.flags = (p.sprig.mirror() ? 1u : 0u) | (p.sprig.crown() ? 2u : 0u);
		m_feet[first + k] = p.foot;
	}
}

// A block's plants let go: its span and its block slot free
void GpuDraw::release(v3s16 bp)
{
	const auto it = m_held.find(bp);
	if (it == m_held.end())
		return;
	const Held held = it->second;
	m_held.erase(it);
	m_spans.give(held.first, held.count);
	for (u32 i = held.first; i < held.first + held.count; i++)
		m_slots[i].species = NONE;
	m_blocks_at[held.slot] = NO_BLOCK;
	m_free_blocks.push_back(held.slot);
	m_drawn.erase(bp); // (held again, it's drawn whole only once the GPU says so again)
}

// What the shader said the plants want (asked a frame or two since), if it's here yet: each species' details, and how
// near the nearest wanting it is (the catalogue makes the nearest first). Whether it was.
bool GpuDraw::read()
{
	std::vector<u32> wanted((size_t)m_wanted_kinds * LEVELS + m_asked_blocks.size());
	if (wanted.empty() || !o.driver->readGpuBuffer(m_wanted.id, wanted.data(), wanted.size() * sizeof(u32))) {
		if (wanted.empty())
			m_reading = false;
		return false;
	}
	TF_ZONE("Plants: wanted, read");
	m_reading = false;
	m_needed.clear();
	for (u32 s = 0; s < m_wanted_kinds; s++)
		for (int level = 0; level < LEVELS; level++) {
			const u32 bits = wanted[(size_t)s * LEVELS + level];
			if (bits == NONE)
				continue;
			float away;
			std::memcpy(&away, &bits, sizeof(away));
			m_needed.push_back({ s, level, away });
		}
	// each block whose crowns were all drawn (in view or not), as it was when asked: the far view may give it up
	m_drawn.clear();
	const u32 *missed = wanted.data() + (size_t)m_wanted_kinds * LEVELS;
	for (size_t slot = 0; slot < m_asked_blocks.size(); slot++) {
		const auto &[bp, changed] = m_asked_blocks[slot];
		const auto it = m_held.find(bp);
		if (bp != NO_BLOCK && missed[slot] == 0 && it != m_held.end() && it->second.changed == changed)
			m_drawn.insert(bp);
	}
	return true;
}

// The needed meshes looked up (and asked for) in the catalogue: each the one made, or the nearest made meanwhile; a
// detail none's needed at, the nearest needed (of two as near, the coarser: cheaper to draw)
void GpuDraw::resolve()
{
	TF_ZONE("Plants: resolve");
	m_species_mesh.assign(m_species_key.size(), {});
	// (only a mesh in the near arena can be drawn, table: one made and not there yet, or let go of from it, counted as
	// there, its columns were given up by the far view and stood bare till it came, sprint 178)
	const auto drawable = [&](scene::IMesh *mesh) { return mesh && o.catalogue.near(mesh) ? mesh : nullptr; };
	for (const Needed &n : m_needed) {
		const auto &[forest, id, kind, picked] = m_species_key[n.species];
		m_species_mesh[n.species][n.level] = drawable(o.catalogue.get(forest, id, kind, 16 >> n.level, n.away, picked));
	}
	// a crown drawn finer than the sun's look is cast at, that too (sprint 160): its shadow its coarse mesh's, never the
	// near one's millions of quads drawn again
	for (const Needed &n : m_needed) {
		const auto &[forest, id, kind, picked] = m_species_key[n.species];
		if (kind == Catalogue::Kind::Crown && n.level < SHADOW_LEAST && !m_species_mesh[n.species][SHADOW_LEAST])
			m_species_mesh[n.species][SHADOW_LEAST] = drawable(o.catalogue.get(forest, id, kind, 16 >> SHADOW_LEAST, n.away, picked));
	}
	// a block with a plant of no mesh at all yet: the far view's plants stay there meanwhile
	m_waiting.clear();
	m_asks++;
	std::vector<bool> none(m_species_mesh.size());
	for (size_t s = 0; s < m_species_mesh.size(); s++)
		none[s] = std::none_of(m_species_mesh[s].begin(), m_species_mesh[s].end(), [](scene::IMesh *m) { return m; });
	// (by block, each its few species: not every plant)
	for (const auto &[bp, held] : m_held)
		for (u32 k : held.kinds)
			if (none[k]) {
				m_waiting.insert(bp);
				break;
			}
	// and one the GPU hasn't yet said it drew whole (sprint 181: the hand-over by what was drawn, not what was guessed)
	for (const auto &[bp, held] : m_held)
		if (!m_drawn.count(bp))
			m_waiting.insert(bp);
	for (auto &levels : m_species_mesh)
		for (int level = 0; level < LEVELS; level++)
			for (int by = 1; !levels[level] && by < LEVELS; by++)
				for (int at : { level + by, level - by })
					if (!levels[level] && at >= 0 && at < LEVELS && levels[at])
						levels[level] = levels[at];
}

// The meshes drawn as the GPU's tables: each species' at each detail, each mesh's buffers its draw commands (one set
// a winding)
void GpuDraw::table()
{
	std::unordered_map<scene::IMesh *, u32> index;
	m_mesh_list.clear();
	std::vector<u32> meshes; // first command, buffers
	std::vector<u32> commands;
	m_most_buffers = 1;
	const auto indexOf = [&](scene::IMesh *mesh) -> u32 {
		if (!mesh)
			return NONE;
		if (const auto it = index.find(mesh); it != index.end())
			return it->second;
		const NearHeld *held = o.catalogue.near(mesh);
		if (!held)
			return NONE; // (not in the arena: can't be drawn so)
		const u32 i = (u32)m_mesh_list.size();
		index[mesh] = i;
		m_mesh_list.push_back(mesh);
		meshes.push_back((u32)(commands.size() / 5));
		meshes.push_back((u32)held->ranges().size());
		m_most_buffers = std::max(m_most_buffers, (u32)held->ranges().size());
		for (const auto &r : held->ranges())
			commands.insert(commands.end(), { r.indices, 0u, r.index, r.vertex, 0u });
		return i;
	};
	std::vector<Species> species(std::max<size_t>(m_species_mesh.size(), 1));
	for (size_t s = 0; s < m_species_mesh.size(); s++) {
		Species &out = species[s];
		out = Species{};
		for (int level = 0; level < LEVELS; level++)
			out.mesh[level] = indexOf(m_species_mesh[s][level]);
		for (scene::IMesh *mesh : m_species_mesh[s])
			if (mesh) {
				const aabb3f &box = mesh->getBoundingBox();
				const v3f c = box.getCenter();
				out.ball[0] = c.X, out.ball[1] = c.Y, out.ball[2] = c.Z;
				out.ball[3] = box.getExtent().getLength() * 0.5f;
				break;
			}
	}

	m_eye.table(commands);
	m_sun.table(commands);
	m_species.ensure(o.driver, species.size() * sizeof(Species));
	o.driver->writeGpuBuffer(m_species.id, 0, species.data(), species.size() * sizeof(Species));
	m_meshes.ensure(o.driver, std::max<size_t>(meshes.size(), 2) * sizeof(u32));
	o.driver->writeGpuBuffer(m_meshes.id, 0, meshes.data(), meshes.size() * sizeof(u32));
}

// The plants as the shader's looks read them
Cull::Shared GpuDraw::shared() const
{
	return { /*plants*/ m_plants.id, /*blocks*/ m_blocks.id, /*species*/ m_species.id, /*meshes*/ m_meshes.id,
		/*hidden*/ m_hidden.id, /*wanted*/ m_wanted.id, /*count*/ (u32)m_slots.size(), /*hidden_count*/ m_hidden_count,
		/*kinds*/ (u32)m_species_key.size(), /*room*/ (size_t)m_spans.taken() * m_most_buffers,
		/*block_slots*/ (u32)m_blocks_at.size() };
}

} // namespace plants
