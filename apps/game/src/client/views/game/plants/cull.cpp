// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/cull.h"
#include "src/engine/platform/base/constants.h"
#include <IVideoDriver.h>
#include <algorithm>

namespace plants {

namespace {

constexpr u32 GROUP = 64; // the shader's local_size_x
constexpr u32 LEVELS = 5; // details

} // namespace

Cull::Cull(Opts o) :
	o(o)
{
	m_load = o.driver->addGpuBuffer(4 * sizeof(u32), video::IVideoDriver::E_GPU_BUFFER_START::Zeroed);
}

Cull::~Cull()
{
	for (GpuBuffer *b : { &m_commands, &m_counts, &m_chosen, &m_instances })
		b->free(o.driver);
	o.driver->removeGpuBuffer(m_load);
}

void Cull::table(const std::vector<u32> &commands)
{
	m_command_count = (u32)(commands.size() / 5);
	// the same again for the other winding
	std::vector<u32> both = commands;
	both.insert(both.end(), commands.begin(), commands.end());
	m_commands.ensure(o.driver, std::max<size_t>(both.size(), 5) * sizeof(u32));
	o.driver->writeGpuBuffer(m_commands.id, 0, both.data(), both.size() * sizeof(u32));
	m_counts.ensure(o.driver, std::max<size_t>(4 * m_command_count, 1) * sizeof(u32));
}

void Cull::run(const Shared &shared, const Look &look)
{
	m_instances.ensure(o.driver, std::max<size_t>(shared.room, 1) * sizeof(video::IVideoDriver::SInstance));
	m_chosen.ensure(o.driver, std::max<size_t>(shared.count, 1) * sizeof(u32));
	f32 params[44] = {};
	params[1] = (f32)shared.count;
	params[2] = (f32)m_command_count;
	params[3] = (f32)shared.hidden_count;
	params[4] = look.eye.X, params[5] = look.eye.Y, params[6] = look.eye.Z, params[7] = look.whole_most;
	params[8] = look.pixels;
	params[9] = look.range + MAP_BLOCKSIZE;
	params[10] = BS;
	params[11] = (f32)shared.room;
	// (none: every plane passes, its normal nothing and its distance far below any ball's radius)
	for (int k = 0; k < 6; k++) {
		const core::plane3df p = look.planes ? (*look.planes)[k] : core::plane3df(v3f(0), -1e30f);
		params[12 + 4 * k] = p.Normal.X, params[13 + 4 * k] = p.Normal.Y, params[14 + 4 * k] = p.Normal.Z;
		params[15 + 4 * k] = p.D;
	}
	params[36] = look.asking ? 1.f : 0.f;
	params[37] = (f32)shared.kinds;
	params[38] = look.budget;
	params[39] = (f32)look.least;
	params[40] = look.centre.X, params[41] = look.centre.Y, params[42] = look.centre.Z;
	params[43] = (f32)shared.block_slots;
	const u32 follow = look.following ? look.following->m_load : m_load;
	const u32 buffers[] = { shared.plants, shared.blocks, shared.species, shared.meshes, m_commands.id, m_counts.id,
		m_chosen.id, m_instances.id, shared.hidden, shared.wanted, m_load, follow };
	const u32 groups = (shared.count + GROUP - 1) / GROUP;
	// 0: the counts zeroed (and what's wanted), 1: chosen, 2: laid out, 3: placed
	const u32 zero_groups = (std::max({ 4 * m_command_count, look.asking ? std::max(LEVELS * shared.kinds, shared.block_slots) : 0u, 3u }) + GROUP - 1) / GROUP;
	for (int pass = 0; pass <= (m_command_count ? 3 : 1); pass++) {
		params[0] = (f32)pass;
		o.driver->runCompute(o.program, buffers, 12, params, 11,pass == 0 ? zero_groups : pass == 2 ? 1 : groups);
	}
}

void Cull::draw(video::SMaterial material)
{
	if (!m_command_count)
		return;
	o.driver->setTransform(video::ETS_WORLD, core::matrix4());
	for (int mirror = 0; mirror < 2; mirror++) {
		// (a mirrored plant's winding is turned: the side culled swaps)
		if (mirror) {
			const bool back = material.BackfaceCulling;
			material.BackfaceCulling = material.FrontfaceCulling;
			material.FrontfaceCulling = back;
		}
		o.driver->setMaterial(material);
		o.driver->drawNearIndirect(m_commands.id, mirror * m_command_count, m_command_count, m_instances.id);
	}
}

} // namespace plants
