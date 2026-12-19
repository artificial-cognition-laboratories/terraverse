// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/render/map/near_draws.h"
#include "src/engine/render/map/mesh/near_buffer.h"
#include "src/engine/render/shaders/shader.h"
#include "library/platform/trace/trace.h"
#include <cstring>

NearDraws::NearDraws(Opts o) :
	m_shaders(o.shaders)
{}

bool NearDraws::add(scene::IMeshBuffer *buf, const core::matrix4 &world)
{
	const auto *near = dynamic_cast<const NearBuffer *>(buf);
	if (!near || !near->placed())
		return false;
	const video::SMaterial &material = near->getMaterial();
	if (m_used == 0 || m_batches[m_used - 1].material != material) {
		if (m_used == m_batches.size())
			m_batches.emplace_back();
		Batch &b = m_batches[m_used++];
		b.material = material;
		b.runs.clear();
		b.instances.clear();
	}
	Batch &b = m_batches[m_used - 1];
	video::IVideoDriver::SInstance instance;
	std::memcpy(instance.world, world.pointer(), sizeof(instance.world));
	instance.light = video::SColor(0xffffffff); // (the node shader lights by its vertices)
	video::IVideoDriver::SNearRun run;
	run.range = *near->placed();
	run.first = (u32)b.instances.size();
	b.instances.push_back(instance);
	b.runs.push_back(run);
	return true;
}

void NearDraws::draw(video::IVideoDriver *driver, const std::function<void(video::SMaterial &)> &ready)
{
	size_t draws = 0;
	for (size_t i = 0; i < m_used; i++) {
		Batch &b = m_batches[i];
		video::SMaterial material = b.material;
		ready(material);
		material.MaterialType = twin(material.MaterialType);
		driver->setMaterial(material);
		driver->setTransform(video::ETS_WORLD, core::IdentityMatrix);
		driver->drawNear(b.runs.data(), (u32)b.runs.size(), b.instances.data(), (u32)b.instances.size());
		draws += b.runs.size();
	}
	trace::count("Map: batches [#]", (double)m_used, trace::Fold::Last);
	trace::count("Map: buffers batched [#]", (double)draws, trace::Fold::Last);
	m_used = 0;
}

video::E_MATERIAL_TYPE NearDraws::twin(video::E_MATERIAL_TYPE material)
{
	auto it = m_twins.find((int)material);
	if (it == m_twins.end())
		it = m_twins.emplace((int)material, m_shaders.instanced(material)).first;
	return it->second;
}
