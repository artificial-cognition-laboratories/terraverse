// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/gpu_draw.h"
#include "src/client/views/game/plants/found.h"
#include "src/client/render/map/mesh/near_held.h"
#include "src/client/render/shaders/shader.h"
#include "src/shared/base/exceptions.h"
#include "src/shared/base/constants.h"
#include "library/trace/trace.h"
#include <IVideoDriver.h>
#include <SViewFrustum.h>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <sstream>

namespace plants {

namespace {

constexpr u32 GROUP = 64; // the shader's local_size_x
constexpr int LEVELS = 5; // details, finest first: 16 voxels a node down to 1
constexpr auto ASK_EVERY = std::chrono::milliseconds(250);
constexpr u32 NONE = 0xFFFFFFFFu;

std::string sourceOf(const char *shader, const char *file);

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
	o(o)
{
	static_assert(sizeof(Plant) == 80 && sizeof(Species) == 48, "as the shader's");
	m_program = o.driver->addCompute(sourceOf("plants_cull", "opengl_compute.glsl").c_str());
}

GpuDraw::~GpuDraw()
{
	for (u32 b : { m_plants, m_blocks, m_species, m_meshes, m_commands, m_counts, m_chosen, m_instances, m_hidden })
		if (b)
			o.driver->removeGpuBuffer(b);
	o.driver->removeCompute(m_program);
}

const Standing *GpuDraw::at(v3s16 foot) const
{
	const auto it = m_foot.find(foot);
	return it == m_foot.end() || !m_standing ? nullptr : &(*m_standing)[it->second];
}

void GpuDraw::draw(const Frame &f)
{
	if (f.found != m_found || &f.standing != m_standing)
		upload(f);
	if (!m_count)
		return;
	// where each block's drawn this frame (one not drawn: its plants far off, culled)
	std::vector<core::matrix4> worlds(m_blocks_at.size());
	for (size_t b = 0; b < m_blocks_at.size(); b++) {
		if (const std::optional<core::matrix4> w = Found::blockWorld(m_blocks_at[b], f.map, f.offset))
			worlds[b] = *w;
		else
			worlds[b].setTranslation(v3f(1e9f));
	}
	ensure(m_blocks, m_blocks_n, worlds.size() * sizeof(core::matrix4));
	o.driver->writeGpuBuffer(m_blocks, 0, worlds.data(), worlds.size() * sizeof(core::matrix4));
	// the meshes each block's distance needs, a few times a second, and whenever the catalogue's changed
	const auto now = std::chrono::steady_clock::now();
	// (what each plant needs, a few times a second; the catalogue's meshes looked up again whenever it's changed: a mesh
	// let go of and another made where it was mustn't be drawn for it)
	if (now - m_asked >= ASK_EVERY || m_needed_stale) {
		ask(f, worlds);
		m_asked = now;
		m_needed_stale = false;
		m_catalogue = ~0ull;
	}
	if (o.catalogue.generation() != m_catalogue) {
		m_catalogue = o.catalogue.generation();
		resolve();
		table();
	}
	if (!m_command_count)
		return;
	std::vector<u32> hidden;
	for (const v3s16 &foot : f.bent)
		if (const auto it = m_foot.find(foot); it != m_foot.end())
			hidden.push_back(it->second);
	ensure(m_hidden, m_hidden_n, std::max<size_t>(hidden.size(), 1) * sizeof(u32));
	o.driver->writeGpuBuffer(m_hidden, 0, hidden.data(), hidden.size() * sizeof(u32));

	const size_t room = (size_t)m_count * m_most_buffers;
	ensure(m_instances, m_instances_n, room * sizeof(video::IVideoDriver::SInstance));
	ensure(m_chosen, m_chosen_n, (size_t)m_count * sizeof(u32));
	f32 params[40] = {};
	params[1] = (f32)m_count;
	params[2] = (f32)m_command_count;
	params[3] = (f32)hidden.size();
	params[4] = f.eye.X, params[5] = f.eye.Y, params[6] = f.eye.Z, params[7] = f.whole_most;
	params[8] = f.sight.pixels / f.sight.scale;
	params[9] = f.range + MAP_BLOCKSIZE;
	params[10] = BS;
	params[11] = (f32)room;
	for (int k = 0; k < scene::SViewFrustum::VF_PLANE_COUNT; k++) {
		const core::plane3df &p = f.frustum.planes[k];
		params[12 + 4 * k] = p.Normal.X, params[13 + 4 * k] = p.Normal.Y, params[14 + 4 * k] = p.Normal.Z;
		params[15 + 4 * k] = p.D;
	}
	const u32 buffers[] = { m_plants, m_blocks, m_species, m_meshes, m_commands, m_counts, m_chosen, m_instances, m_hidden };
	const u32 groups = (m_count + GROUP - 1) / GROUP;
	// 0: the counts zeroed, 1: chosen, 2: laid out, 3: placed
	const u32 zero_groups = (4 * m_command_count + GROUP - 1) / GROUP;
	for (int pass = 0; pass <= 3; pass++) {
		params[0] = (f32)pass;
		o.driver->runCompute(m_program, buffers, 9, params, 10, pass == 0 ? zero_groups : pass == 2 ? 1 : groups);
	}
	// each winding in one call
	video::SMaterial material = *o.catalogue.instanced();
	o.driver->setTransform(video::ETS_WORLD, core::matrix4());
	for (int mirror = 0; mirror < 2; mirror++) {
		material.BackfaceCulling = !mirror;
		material.FrontfaceCulling = mirror;
		o.driver->setMaterial(material);
		o.driver->drawNearIndirect(m_commands, mirror * m_command_count, m_command_count, m_instances);
	}
	trace::count("Plants: on the GPU [#]", (double)m_count, trace::Fold::Last);
	trace::count("Plants: species × details needed [#]", (double)m_needed.size(), trace::Fold::Last);
	const video::IVideoDriver::SNearHeld arena = o.driver->nearHeld();
	trace::count("Near arena: on the card [MB]", arena.bytes / 1e6, trace::Fold::Last);
	trace::count("Near arena: used [MB]", arena.used / 1e6, trace::Fold::Last);
	trace::count("Plants: meshes drawn [#]", (double)m_mesh_list.size(), trace::Fold::Last);
}

// What's found, written to the GPU: each plant, its block's slot and its species'
void GpuDraw::upload(const Frame &f)
{
	TF_ZONE("Plants: upload");
	m_found = f.found;
	m_standing = &f.standing;
	std::unordered_map<v3s16, u32> &block_of = m_block_of;
	block_of.clear();
	m_blocks_at.clear();
	m_foot.clear();
	m_foot.reserve(f.standing.size());
	std::vector<Plant> plants;
	plants.reserve(f.standing.size());
	m_plant_block.clear();
	m_plant_species.clear();
	// (plants come a block at a time, and a block's are mostly a few species: each looked up only when it changes, so
	// eighteen thousand plants are a few hundred lookups, not 13 ms of them)
	v3s16 last_block(S16_MIN, S16_MIN, S16_MIN);
	u64 last_species = ~0ull;
	u32 block = 0, species = 0;
	for (u32 i = 0; i < f.standing.size(); i++) {
		const Standing &p = f.standing[i];
		if (p.block != last_block) {
			last_block = p.block;
			auto [b, fresh] = block_of.try_emplace(p.block, (u32)m_blocks_at.size());
			if (fresh)
				m_blocks_at.push_back(p.block);
			block = b->second;
		}
		const bool crown = p.sprig.crown();
		const u64 key = ((u64)p.sprig.forest << 32) ^ ((u64)p.sprig.id << 1) ^ (crown ? 1u : 0u);
		if (key != last_species) {
			last_species = key;
			auto [s, new_species] = m_species_of.try_emplace(key, (u32)m_species_key.size());
			if (new_species) {
				m_species_key.push_back(Key(p.sprig.forest, p.sprig.id, crown ? Catalogue::Kind::Crown : Catalogue::Kind::Whole));
				m_species_mesh.push_back({});
			}
			species = s->second;
		}
		Plant out;
		std::memcpy(out.local, p.local.pointer(), sizeof(out.local));
		out.block = block;
		out.species = species;
		m_plant_block.push_back(block);
		m_plant_species.push_back(species);
		out.light = p.light.color;
		out.flags = (p.sprig.mirror() ? 1u : 0u) | (p.sprig.crown() ? 2u : 0u);
		plants.push_back(out);
		m_foot[p.foot] = i;
	}
	m_count = (u32)plants.size();
	ensure(m_plants, m_plants_n, std::max<size_t>(plants.size(), 1) * sizeof(Plant));
	o.driver->writeGpuBuffer(m_plants, 0, plants.data(), plants.size() * sizeof(Plant));
	m_needed_stale = true; // (asked again: other blocks, other plants)
}

// Each plant's detail as the GPU will pick it (plants_cull's rule, from its foot): which species are needed at which
// detail, and how near the nearest of them is (the catalogue makes the nearest first). Only what's drawn is asked for.
void GpuDraw::ask(const Frame &f, const std::vector<core::matrix4> &worlds)
{
	TF_ZONE("Plants: ask");
	std::vector<std::array<float, LEVELS>> nearest(m_species_key.size());
	for (auto &n : nearest)
		n.fill(-1.f);
	for (size_t i = 0; i < m_plant_block.size(); i++) {
		const Standing &p = (*m_standing)[i];
		v3f foot(0, 0, 0);
		(worlds[m_plant_block[i]] * p.local).transformVect(foot);
		const float away = (foot - f.eye).getLength() / BS;
		if (away > (p.sprig.crown() ? f.range + MAP_BLOCKSIZE : std::min(f.whole_most, f.range + MAP_BLOCKSIZE)))
			continue;
		const int level = std::clamp(f.sight.exponent(away) + 4, 0, LEVELS - 1);
		float &at = nearest[m_plant_species[i]][level];
		if (at < 0 || away < at)
			at = away;
	}
	m_needed.clear();
	for (u32 s = 0; s < nearest.size(); s++)
		for (int level = 0; level < LEVELS; level++)
			if (nearest[s][level] >= 0)
				m_needed.push_back({ s, level, nearest[s][level] });
}

// The needed meshes looked up (and asked for) in the catalogue: each the one made, or the nearest made meanwhile; a
// detail none's needed at, the nearest needed (of two as near, the coarser: cheaper to draw)
void GpuDraw::resolve()
{
	TF_ZONE("Plants: resolve");
	m_species_mesh.assign(m_species_key.size(), {});
	for (const Needed &n : m_needed) {
		const auto [forest, id, kind] = m_species_key[n.species];
		m_species_mesh[n.species][n.level] = o.catalogue.get(forest, id, kind, 16 >> n.level, n.away);
	}
	// a block with a plant of no mesh at all yet: the far view's plants stay there meanwhile
	m_waiting.clear();
	m_asks++;
	std::vector<bool> none(m_species_mesh.size());
	for (size_t s = 0; s < m_species_mesh.size(); s++)
		none[s] = std::none_of(m_species_mesh[s].begin(), m_species_mesh[s].end(), [](scene::IMesh *m) { return m; });
	for (size_t i = 0; i < m_plant_species.size(); i++)
		if (none[m_plant_species[i]])
			m_waiting.insert((*m_standing)[i].block);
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

	m_command_count = (u32)(commands.size() / 5);
	// the same again for the other winding
	const std::vector<u32> once = commands;
	commands.insert(commands.end(), once.begin(), once.end());
	ensure(m_species, m_species_n, species.size() * sizeof(Species));
	o.driver->writeGpuBuffer(m_species, 0, species.data(), species.size() * sizeof(Species));
	ensure(m_meshes, m_meshes_n, std::max<size_t>(meshes.size(), 2) * sizeof(u32));
	o.driver->writeGpuBuffer(m_meshes, 0, meshes.data(), meshes.size() * sizeof(u32));
	ensure(m_commands, m_commands_n, std::max<size_t>(commands.size(), 5) * sizeof(u32));
	o.driver->writeGpuBuffer(m_commands, 0, commands.data(), commands.size() * sizeof(u32));
	ensure(m_counts, m_counts_n, std::max<size_t>(4 * m_command_count, 1) * sizeof(u32));
}

// A buffer at least `bytes` long (made anew, half as long again, when it isn't)
void GpuDraw::ensure(u32 &buffer, size_t &have, size_t bytes)
{
	if (buffer && have >= bytes)
		return;
	if (buffer)
		o.driver->removeGpuBuffer(buffer);
	have = std::max(bytes, have + have / 2);
	buffer = o.driver->addGpuBuffer(have);
}

namespace {

std::string sourceOf(const char *shader, const char *file)
{
	const std::string path = getShaderPath(shader, file);
	std::ifstream in(path);
	if (path.empty() || !in)
		throw BaseException(std::string("plants: no shader ") + shader + "/" + file);
	std::stringstream s;
	s << in.rdbuf();
	return s.str();
}

} // namespace

} // namespace plants
