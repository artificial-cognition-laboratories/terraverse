// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/sward/gpu.h"
#include "src/client/views/game/plants/found.h"
#include "src/client/render/map/mesh/near_held.h"
#include "src/client/render/shaders/shader.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/util/math/numeric.h"
#include "library/platform/trace/trace.h"
#include <IMesh.h>
#include <IVideoDriver.h>
#include <SViewFrustum.h>
#include <algorithm>

namespace sward {

namespace {

constexpr u32 GROUP = 64;         // the shader's local_size_x
constexpr u32 NONE = 0xFFFFFFFFu;
constexpr auto ASK_EVERY = std::chrono::milliseconds(250);
constexpr size_t ROOM = 400'000;   // instances laid out a frame at most

} // namespace

// As the shader's (sward_cull): std430
struct Gpu::Slot
{
	f32 local[16];
	u32 block, species, light;
	f32 rank;
};
struct Gpu::Species
{
	f32 top, radius;
	u32 mesh[3];
	u32 facing; // the details whose mesh is turned to face the eye (Source::facing)
	u32 pad[2];
};

Gpu::Gpu(Opts o) :
	o(std::move(o)),
	m_program(this->o.driver->addCompute(readShaderFile("sward_cull", "opengl_compute.glsl").c_str()))
{
	static_assert(sizeof(Slot) == 80 && sizeof(Species) == 32, "as the shader's");
}

Gpu::~Gpu()
{
	for (plants::GpuBuffer *b : { &m_tufts, &m_blocks, &m_species, &m_meshes, &m_commands, &m_counts, &m_chosen, &m_instances })
		b->free(o.driver);
	o.driver->removeCompute(m_program);
}

void Gpu::draw(const Frame &f)
{
	if (f.fields.generation() != m_fields)
		upload(f.fields);
	if (!m_spans.taken())
		return;
	place(f);
	// (the meshes looked up again whenever the catalogue's changed, before they're read: one it's let go of is gone,
	// and a pointer to it kept would be read freed)
	const auto now = std::chrono::steady_clock::now();
	const bool changed = o.source.generation() != m_source || m_species_key.size() != m_tabled;
	if (changed || now - m_asked >= ASK_EVERY) {
		m_asked = now;
		if (ask(f) || changed) {
			m_source = o.source.generation();
			m_tabled = m_species_key.size();
			table();
		}
	}
	if (!m_command_count)
		return;
	TF_ZONE("Grass: chosen and drawn");
	const u32 count = m_spans.end();
	m_instances.ensure(o.driver, ROOM * sizeof(video::IVideoDriver::SInstance));
	m_chosen.ensure(o.driver, std::max<size_t>(count, 1) * 2 * sizeof(u32));
	f32 params[36] = {};
	params[1] = (f32)count;
	params[2] = (f32)m_command_count;
	params[3] = (f32)ROOM;
	params[4] = f.eye.X, params[5] = f.eye.Y, params[6] = f.eye.Z, params[7] = BS;
	params[8] = o.rings.near, params[9] = o.rings.middle, params[10] = o.rings.reach, params[11] = (f32)m_species_key.size();
	for (int k = 0; k < 6; k++) {
		const core::plane3df &p = f.frustum.planes[k];
		params[12 + 4 * k] = p.Normal.X, params[13 + 4 * k] = p.Normal.Y, params[14 + 4 * k] = p.Normal.Z;
		params[15 + 4 * k] = p.D;
	}
	const u32 buffers[] = { m_tufts.id, m_blocks.id, m_species.id, m_meshes.id, m_commands.id, m_counts.id, m_chosen.id,
		m_instances.id };
	const u32 groups = (count + GROUP - 1) / GROUP, zero_groups = (2 * m_command_count + GROUP - 1) / GROUP;
	for (int pass = 0; pass <= 3; pass++) {
		params[0] = (f32)pass;
		o.driver->runCompute(m_program, buffers, 8, params, 9, pass == 0 ? zero_groups : pass == 2 ? 1 : groups);
	}
	o.driver->setTransform(video::ETS_WORLD, core::matrix4());
	o.driver->setMaterial(o.material);
	o.driver->drawNearIndirect(m_commands.id, 0, m_command_count, m_instances.id);
	trace::count(std::string(o.name) + ": tufts on the GPU [#]", (double)m_spans.taken(), trace::Fold::Last);
	trace::count(std::string(o.name) + ": blocks [#]", (double)m_held.size(), trace::Fold::Last);
	trace::count(std::string(o.name) + ": kinds [#]", (double)m_species_key.size(), trace::Fold::Last);
}

// The blocks whose tufts changed written again (only their slots, unless the buffer had to grow)
void Gpu::upload(const Fields &fields)
{
	TF_ZONE("Grass: upload");
	m_fields = fields.generation();
	std::vector<v3s16> gone;
	for (const auto &[bp, held] : m_held)
		if (!fields.block(o.kind, bp))
			gone.push_back(bp);
	for (const v3s16 &bp : gone)
		release(bp);
	fields.eachBlock(o.kind, [&](v3s16 bp, const std::vector<Tuft> &tufts, u64 changed) {
		const auto it = m_held.find(bp);
		if (it == m_held.end() ? !tufts.empty() : it->second.changed != changed)
			hold(bp, tufts, changed);
	});
	if (m_dirty_to <= m_dirty_from)
		return;
	const size_t had = m_tufts.bytes;
	m_tufts.ensure(o.driver, std::max<size_t>(m_slots.size(), 1) * sizeof(Slot));
	if (m_tufts.bytes != had)
		m_dirty_from = 0, m_dirty_to = m_slots.size(); // (made anew: all of it)
	o.driver->writeGpuBuffer(m_tufts.id, m_dirty_from * sizeof(Slot), m_slots.data() + m_dirty_from,
			(m_dirty_to - m_dirty_from) * sizeof(Slot));
	m_dirty_from = m_dirty_to = 0;
}

// A block's tufts held anew: its old span given back, a new one taken and filled
void Gpu::hold(v3s16 bp, const std::vector<Tuft> &tufts, u64 changed)
{
	release(bp);
	if (tufts.empty())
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
	const u32 first = m_spans.take((u32)tufts.size());
	if (m_spans.end() > m_slots.size()) {
		Slot none{};
		none.species = NONE;
		m_slots.resize(m_spans.end(), none);
	}
	m_held[bp] = Held{ first, (u32)tufts.size(), slot, changed };
	for (u32 k = 0; k < tufts.size(); k++) {
		const Tuft &t = tufts[k];
		const u64 key = ((u64)t.forest << 32) | t.id;
		auto [s, fresh] = m_species_of.try_emplace(key, (u32)m_species_key.size());
		if (fresh) {
			m_species_key.emplace_back(t.forest, t.id);
			m_species_away.push_back(o.rings.reach);
			m_species_mesh.push_back({});
		}
		Slot &out = m_slots[first + k];
		std::copy(t.local.pointer(), t.local.pointer() + 16, out.local);
		out.block = slot;
		out.species = s->second;
		out.light = t.light.color;
		out.rank = t.rank;
	}
	const size_t from = first, to = first + tufts.size();
	m_dirty_from = m_dirty_to > m_dirty_from ? std::min(m_dirty_from, from) : from;
	m_dirty_to = std::max(m_dirty_to, to);
}

void Gpu::release(v3s16 bp)
{
	const auto it = m_held.find(bp);
	if (it == m_held.end())
		return;
	const Held &h = it->second;
	for (u32 k = h.first; k < h.first + h.count; k++)
		m_slots[k].species = NONE;
	m_spans.give(h.first, h.count);
	m_blocks_at[h.slot] = v3s16(S16_MIN, S16_MIN, S16_MIN);
	m_free_blocks.push_back(h.slot);
	const size_t from = h.first, to = h.first + h.count;
	m_dirty_from = m_dirty_to > m_dirty_from ? std::min(m_dirty_from, from) : from;
	m_dirty_to = std::max(m_dirty_to, to);
	m_held.erase(it);
}

// Where each block's drawn this frame (none: zero, and its tufts aren't)
void Gpu::place(const Frame &f)
{
	std::vector<core::matrix4> worlds(std::max<size_t>(m_blocks_at.size(), 1), core::matrix4(core::matrix4::EM4CONST_NOTHING));
	for (size_t s = 0; s < m_blocks_at.size(); s++) {
		std::fill(worlds[s].pointer(), worlds[s].pointer() + 16, 0.f);
		if (m_blocks_at[s].X == S16_MIN)
			continue;
		if (const std::optional<core::matrix4> w = plants::Found::blockWorld(m_blocks_at[s], f.map, f.offset))
			worlds[s] = *w;
	}
	m_blocks.ensure(o.driver, worlds.size() * sizeof(core::matrix4));
	o.driver->writeGpuBuffer(m_blocks.id, 0, worlds.data(), worlds.size() * sizeof(core::matrix4));
}

// Each grass's meshes asked for, so they're made and kept: the nearest block it's in first; one out of reach let go of
// (the catalogue frees what's unasked for). Whether any changed.
bool Gpu::ask(const Frame &f)
{
	TF_ZONE("Grass: meshes asked");
	std::fill(m_species_away.begin(), m_species_away.end(), o.rings.reach * 2);
	const v3f eye = f.eye / BS + intToFloat(f.offset, 1);
	for (const auto &[bp, held] : m_held) {
		const float away = (intToFloat(bp * MAP_BLOCKSIZE + MAP_BLOCKSIZE / 2, 1) - eye).getLength();
		for (u32 k = held.first; k < held.first + held.count; k++) {
			float &nearest = m_species_away[m_slots[k].species];
			nearest = std::min(nearest, away);
		}
	}
	bool changed = false;
	for (size_t s = 0; s < m_species_key.size(); s++) {
		const std::array<scene::IMesh *, 3> meshes = o.source.meshes(m_species_key[s].first, m_species_key[s].second,
				m_species_away[s]);
		changed = changed || meshes != m_species_mesh[s];
		m_species_mesh[s] = meshes;
	}
	size_t made = 0;
	for (const auto &m : m_species_mesh)
		made += (m[0] != nullptr) + (m[1] != nullptr) + (m[2] != nullptr);
	trace::count(std::string(o.name) + ": meshes had [#]", (double)made, trace::Fold::Last);
	return changed;
}

// The meshes as the shader reads them: each grass's at each detail, and each mesh's buffers as draw commands
void Gpu::table()
{
	TF_ZONE("Grass: table");
	std::unordered_map<scene::IMesh *, u32> index;
	std::vector<u32> meshes, commands;
	const auto indexOf = [&](scene::IMesh *mesh) -> u32 {
		if (!mesh)
			return NONE;
		if (const auto it = index.find(mesh); it != index.end())
			return it->second;
		const NearHeld *held = o.source.near(mesh);
		if (!held)
			return NONE;
		const u32 i = (u32)(meshes.size() / 2);
		index[mesh] = i;
		meshes.push_back((u32)(commands.size() / 5));
		meshes.push_back((u32)held->ranges().size());
		for (const auto &r : held->ranges())
			commands.insert(commands.end(), { r.indices, 0u, r.index, r.vertex, 0u });
		return i;
	};
	std::vector<Species> species(std::max<size_t>(m_species_mesh.size(), 1));
	for (size_t s = 0; s < m_species_mesh.size(); s++) {
		Species &out = species[s];
		out = Species{};
		out.top = 1;
		out.facing = o.source.facing();
		for (int level = 0; level < 3; level++)
			out.mesh[level] = indexOf(m_species_mesh[s][level]);
		for (scene::IMesh *mesh : m_species_mesh[s])
			if (mesh) {
				const aabb3f &box = mesh->getBoundingBox();
				out.top = std::max(box.MaxEdge.Y, 1e-3f);
				out.radius = std::max({ -box.MinEdge.X, box.MaxEdge.X, -box.MinEdge.Z, box.MaxEdge.Z });
				break;
			}
	}
	m_command_count = (u32)(commands.size() / 5);
	float tallest = 0;
	for (const Species &s : species)
		tallest = std::max(tallest, s.top);
	trace::count(std::string(o.name) + ": tallest [blocks]", tallest, trace::Fold::Last);
	trace::count(std::string(o.name) + ": meshes tabled [#]", (double)index.size(), trace::Fold::Last);
	trace::count(std::string(o.name) + ": commands [#]", (double)m_command_count, trace::Fold::Last);
	m_species.ensure(o.driver, species.size() * sizeof(Species));
	o.driver->writeGpuBuffer(m_species.id, 0, species.data(), species.size() * sizeof(Species));
	if (meshes.empty())
		meshes = { 0, 0 };
	m_meshes.ensure(o.driver, meshes.size() * sizeof(u32));
	o.driver->writeGpuBuffer(m_meshes.id, 0, meshes.data(), meshes.size() * sizeof(u32));
	if (!m_command_count)
		return;
	m_commands.ensure(o.driver, commands.size() * sizeof(u32));
	o.driver->writeGpuBuffer(m_commands.id, 0, commands.data(), commands.size() * sizeof(u32));
	m_counts.ensure(o.driver, 2 * m_command_count * sizeof(u32));
}

} // namespace sward
