// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/gpu_blocks.h"
#include "src/client/render/map/mesh/mapblock_mesh.h"
#include "src/client/render/map/mesh/near_buffer.h"
#include "src/client/render/shaders/shader.h"
#include "src/client/views/game/sky/atlas_view.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "library/platform/trace/trace.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/system/log.h"
#include <IMaterialRenderer.h>
#include <IVideoDriver.h>
#include <SViewFrustum.h>
#include <algorithm>
#include <unordered_set>

namespace {

constexpr u32 LOCAL_SIZE = 64; // the shader's local_size_x
constexpr u32 NONE = 0xFFFFFFFFu;
// how far the eye may go from the anchor before every block's held again from a new one (nodes): floats stay exact
constexpr float REBASE = 4096;

} // namespace

// As the shader's (blocks_cull): std430
struct GpuBlocks::Block
{
	f32 centre[4]; // its middle from the anchor (nodes); w: 1 if held
	f32 ball[4];   // its mesh's bounding ball: middle (its mesh's coordinates, BS), radius (BS)
};
// DrawElementsIndirectCommand: its instance its block's slot
struct GpuBlocks::Command
{
	u32 count, instances, first;
	s32 vertex;
	u32 block;
};

std::unique_ptr<GpuBlocks> GpuBlocks::boot(Opts o)
{
	if (!g_settings->getBool("map_gpu") || !o.driver->queryFeature(video::EVDF_NEAR_ARENA))
		return nullptr;
	try {
		return std::unique_ptr<GpuBlocks>(new GpuBlocks(o));
	} catch (const std::exception &e) {
		errorstream << "map: every block drawn by the CPU, the GPU's culler couldn't be made: " << e.what() << std::endl;
		return nullptr;
	}
}

GpuBlocks::GpuBlocks(Opts o) :
	o(o)
{
	static_assert(sizeof(Block) == 32 && sizeof(Command) == 20, "as the shader's");
	m_program = o.driver->addCompute(readShaderFile("blocks_cull", "opengl_compute.glsl").c_str());
}

GpuBlocks::~GpuBlocks()
{
	for (u32 b : { m_blocks, m_commands, m_instances, m_visible })
		if (b)
			o.driver->removeGpuBuffer(b);
	o.driver->removeCompute(m_program);
}

const std::vector<GpuBlocks::Left> &GpuBlocks::sync(const std::vector<std::pair<v3s16, MapBlock *>> &drawlist, u64 made,
		const Eye &eye)
{
	TF_ZONE("Map: GPU blocks, synced");
	if (made != m_made) {
		// a new list: those not in it let go
		m_made = made;
		std::unordered_set<v3s16> in;
		in.reserve(drawlist.size());
		for (const auto &[pos, block] : drawlist)
			in.insert(pos);
		std::vector<v3s16> gone;
		for (const auto &[pos, held] : m_held)
			if (!in.count(pos))
				gone.push_back(pos);
		for (const v3s16 &pos : gone)
			release(pos);
		for (auto it = m_never.begin(); it != m_never.end();)
			it = in.count(it->first) ? std::next(it) : m_never.erase(it);
	}
	m_left.clear();
	for (const auto &[pos, block] : drawlist) {
		const MapBlockMesh *mesh = block->mesh.get();
		if (!mesh)
			continue;
		auto it = m_held.find(pos);
		if (it != m_held.end() && (it->second.mesh != mesh || it->second.made != block->meshes_made)) {
			release(pos);
			it = m_held.end();
		}
		bool held = it != m_held.end();
		if (!held) {
			const auto never = m_never.find(pos);
			if (never == m_never.end() || never->second != std::make_pair(mesh, block->meshes_made)) {
				const Hold h = hold(pos, block, eye);
				held = h == Hold::Held;
				if (h == Hold::Never)
					m_never[pos] = { mesh, block->meshes_made };
				else if (never != m_never.end())
					m_never.erase(never);
			}
		}
		if (!held || mesh->transparent() || mesh->hasGround())
			m_left.push_back({ pos, block, held });
	}
	trace::count("Map: GPU blocks held [#]", (double)m_held.size(), trace::Fold::Last);
	trace::count("Map: GPU blocks left to the CPU [#]", (double)m_left.size(), trace::Fold::Last);
	return m_left;
}

void GpuBlocks::draw(const scene::SViewFrustum &frustum, const Eye &eye, const std::function<void(video::SMaterial &)> &ready)
{
	TF_ZONE("Map: GPU blocks, drawn");
	// the eye's turn and where the anchor lands (the planet's: place(); off one, the scene's origin moved)
	core::matrix4 at;
	if (m_anchor) {
		if (eye.atlas) {
			const std::optional<core::matrix4> w = eye.atlas->place(*m_anchor);
			if (!w)
				return;
			at = *w;
		} else
			at.setTranslation(v3f((f32)m_anchor->x - eye.offset.X, (f32)m_anchor->y - eye.offset.Y,
					(f32)m_anchor->z - eye.offset.Z) * BS);
		// (far from it: held again from a new one, next frame)
		if (at.getTranslation().getLength() / BS > REBASE) {
			releaseAll();
			return;
		}
	}
	upload();
	u32 commands = 0;
	for (const Group &g : m_groups)
		commands += (u32)g.commands.size();
	if (!commands || m_slots.empty())
		return;
	const u32 slots = (u32)m_slots.size();
	ensure(m_instances, m_instances_n, slots * sizeof(video::IVideoDriver::SInstance));
	ensure(m_visible, m_visible_n, slots * sizeof(u32));
	f32 params[44] = {};
	params[1] = (f32)slots;
	params[2] = (f32)commands;
	params[3] = BS;
	std::copy(at.pointer(), at.pointer() + 16, params + 4);
	for (int k = 0; k < scene::SViewFrustum::VF_PLANE_COUNT; k++) {
		const core::plane3df &p = frustum.planes[k];
		params[20 + 4 * k] = p.Normal.X, params[21 + 4 * k] = p.Normal.Y, params[22 + 4 * k] = p.Normal.Z;
		params[23 + 4 * k] = p.D;
	}
	const u32 buffers[] = { m_blocks, m_commands, m_instances, m_visible };
	// 0: each block placed and culled, 1: each command on or off
	params[0] = 0;
	o.driver->runCompute(m_program, buffers, 4, params, 11, (slots + LOCAL_SIZE - 1) / LOCAL_SIZE);
	params[0] = 1;
	o.driver->runCompute(m_program, buffers, 4, params, 11, (commands + LOCAL_SIZE - 1) / LOCAL_SIZE);
	u32 first = 0;
	for (const Group &g : m_groups) {
		video::SMaterial material = g.material;
		ready(material);
		o.driver->setMaterial(material);
		o.driver->setTransform(video::ETS_WORLD, core::IdentityMatrix);
		o.driver->drawNearIndirect(m_commands, first, (u32)g.commands.size(), m_instances);
		first += (u32)g.commands.size();
	}
	trace::count("Map: GPU blocks, materials [#]", (double)m_groups.size(), trace::Fold::Last);
	trace::count("Map: GPU blocks, commands [#]", (double)commands, trace::Fold::Last);
}

// A block held if all it draws opaque is in the arena, and it's placed as the eye's turn moved to its middle
GpuBlocks::Hold GpuBlocks::hold(v3s16 pos, MapBlock *block, const Eye &eye)
{
	MapBlockMesh *mesh = block->mesh.get();
	if (mesh->animated())
		return Hold::Never; // (animate changes its materials: the CPU's)
	std::vector<std::pair<scene::IMeshBuffer *, video::IVideoDriver::SNearRange>> runs;
	for (int layer = 0; layer < MAX_TILE_LAYERS; layer++) {
		scene::IMesh *m = mesh->getMesh(layer);
		for (u32 i = 0; m && i < m->getMeshBufferCount(); i++) {
			scene::IMeshBuffer *buf = m->getMeshBuffer(i);
			const video::IMaterialRenderer *r = o.driver->getMaterialRenderer(buf->getMaterial().MaterialType);
			if ((r && r->isTransparent()) || !buf->getIndexCount())
				continue;
			const auto *near = dynamic_cast<const NearBuffer *>(buf);
			if (!near)
				return Hold::Never; // (drawn from RAM, or merged with its neighbours)
			if (!near->placed())
				return Hold::Later; // (still going up)
			runs.emplace_back(buf, *near->placed());
		}
	}
	if (!m_anchor) {
		if (eye.atlas) {
			if (!eye.atlas->eye())
				return Hold::Later;
			m_anchor = eye.atlas->eye()->origin;
		} else
			m_anchor = terragen::Atlas::Vec{ (double)eye.offset.X, (double)eye.offset.Y, (double)eye.offset.Z };
	}
	const std::optional<v3f> c = centre(pos, eye);
	if (!c)
		return Hold::Later; // (not charted yet)
	Held held{ mesh, block->meshes_made, NONE, {} };
	if (!runs.empty()) {
		if (!m_free_slots.empty()) {
			held.slot = m_free_slots.back();
			m_free_slots.pop_back();
		} else {
			held.slot = (u32)m_slots.size();
			m_slots.emplace_back();
		}
		const v3f ball = mesh->getBoundingSphereCenter();
		m_slots[held.slot] = Block{ { c->X, c->Y, c->Z, 1.f }, { ball.X, ball.Y, ball.Z, mesh->getBoundingRadius() } };
	}
	// a block's buffers of one material together, a run of commands
	std::vector<std::pair<u32, video::IVideoDriver::SNearRange>> grouped;
	for (const auto &[buf, range] : runs)
		grouped.emplace_back(group(buf->getMaterial()), range);
	std::stable_sort(grouped.begin(), grouped.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	for (size_t i = 0; i < grouped.size();) {
		const u32 g = grouped[i].first;
		size_t j = i;
		while (j < grouped.size() && grouped[j].first == g)
			j++;
		Group &gr = m_groups[g];
		const u32 first = gr.spans.take((u32)(j - i));
		if (gr.spans.end() > gr.commands.size())
			gr.commands.resize(gr.spans.end(), Command{});
		for (size_t k = i; k < j; k++) {
			const video::IVideoDriver::SNearRange &r = grouped[k].second;
			gr.commands[first + (k - i)] = Command{ r.indices, 0, r.index, (s32)r.vertex, held.slot };
		}
		held.runs.push_back({ g, first, (u32)(j - i) });
		i = j;
	}
	m_held[pos] = std::move(held);
	m_dirty = true;
	return Hold::Held;
}

void GpuBlocks::release(v3s16 pos)
{
	const auto it = m_held.find(pos);
	if (it == m_held.end())
		return;
	for (const auto &[g, first, count] : it->second.runs) {
		m_groups[g].spans.give(first, count);
		for (u32 k = first; k < first + count; k++)
			m_groups[g].commands[k] = Command{};
	}
	if (it->second.slot != NONE) {
		m_slots[it->second.slot] = Block{};
		m_free_slots.push_back(it->second.slot);
	}
	m_held.erase(it);
	m_dirty = true;
}

// Everything let go, and held again (from a new anchor) as the draw list's walked
void GpuBlocks::releaseAll()
{
	m_held.clear();
	m_never.clear();
	m_slots.clear();
	m_free_slots.clear();
	m_groups.clear();
	m_anchor.reset();
	m_dirty = true;
}

// The blocks and the commands written, if they've changed (whole: a few hundred kB at most)
void GpuBlocks::upload()
{
	if (!m_dirty)
		return;
	m_dirty = false;
	if (!m_slots.empty()) {
		ensure(m_blocks, m_blocks_n, m_slots.size() * sizeof(Block));
		o.driver->writeGpuBuffer(m_blocks, 0, m_slots.data(), m_slots.size() * sizeof(Block));
	}
	std::vector<Command> all;
	for (const Group &g : m_groups)
		all.insert(all.end(), g.commands.begin(), g.commands.end());
	if (!all.empty()) {
		ensure(m_commands, m_commands_n, all.size() * sizeof(Command));
		o.driver->writeGpuBuffer(m_commands, 0, all.data(), all.size() * sizeof(Command));
	}
}

u32 GpuBlocks::group(const video::SMaterial &material)
{
	for (u32 g = 0; g < m_groups.size(); g++)
		if (m_groups[g].material == material)
			return g;
	m_groups.push_back(Group{ material, {}, {} });
	return (u32)m_groups.size() - 1;
}

// A block's mesh's origin from the anchor (nodes): on a planet its middle (Atlas::blockChart), off one its corner
std::optional<v3f> GpuBlocks::centre(v3s16 pos, const Eye &eye) const
{
	terragen::Atlas::Vec c;
	if (eye.atlas) {
		const std::optional<terragen::Atlas::Vec> at = eye.atlas->centre(pos);
		if (!at)
			return std::nullopt;
		c = *at;
	} else {
		const v3s16 corner = eye.grid.getMeshPos(pos) * MAP_BLOCKSIZE;
		c = { (double)corner.X, (double)corner.Y, (double)corner.Z };
	}
	return v3f((f32)(c.x - m_anchor->x), (f32)(c.y - m_anchor->y), (f32)(c.z - m_anchor->z));
}

// A buffer at least `bytes` long (made anew, half as long again, when it isn't)
void GpuBlocks::ensure(u32 &buffer, size_t &have, size_t bytes)
{
	if (buffer && have >= bytes)
		return;
	if (buffer)
		o.driver->removeGpuBuffer(buffer);
	have = std::max(bytes, have + have / 2);
	buffer = o.driver->addGpuBuffer(have, video::IVideoDriver::E_GPU_BUFFER_START::Zeroed);
}
