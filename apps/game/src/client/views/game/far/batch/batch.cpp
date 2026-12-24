// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/batch/batch.h"
#include "src/client/views/game/far/batch/shapes.h"
#include "src/client/views/game/far/land/resident.h"
#include "library/platform/trace/trace.h"
#include <mt_opengl.h>
#include <algorithm>
#include <cstring>

namespace far {

namespace {
// The far shaders' tiles' records' binding (far_tiles.glsl)
constexpr unsigned RECORDS_BINDING = 3;
// A mesh of Irrlicht's put in the far arena, its vertices packed as a tile's are
video::IVideoDriver::SNearRange put(video::IVideoDriver *driver, const scene::SMeshBufferLightMap &mesh);
} // namespace

Batch::Batch(Opts o) :
	m_driver(o.driver),
	m_shapes(o.shapes),
	m_faces(put(m_driver, *Boxes::faces())),
	m_smooth(put(m_driver, *Boxes::smooth()))
{
}

Batch::~Batch()
{
	for (Buffers &b : m_sets)
		for (const u32 buffer : { b.instances, b.records, b.commands, b.boxes, b.command_boxes })
			if (buffer)
				m_driver->removeGpuBuffer(buffer);
	m_driver->freeFar(m_faces);
	m_driver->freeFar(m_smooth);
}

void Batch::begin()
{
	m_instances.clear();
	m_records.clear();
	m_boxes.clear();
	m_commands.clear();
	m_command_boxes.clear();
	m_triangles = {};
}

u32 Batch::add(const core::matrix4 &world, const FarRecord &record, const aabb3f &local)
{
	m_boxes.insert(m_boxes.end(), { local.MinEdge.X, local.MinEdge.Y, local.MinEdge.Z, 0.f, local.MaxEdge.X,
		local.MaxEdge.Y, local.MaxEdge.Z, 0.f });
	const u32 slot = (u32)m_records.size();
	video::IVideoDriver::SInstance instance;
	std::memcpy(instance.world, world.pointer(), sizeof(instance.world));
	// (its slot, a byte a channel: far_globe_shader reads it back from the instance's light)
	instance.light = video::SColor(slot);
	m_instances.push_back(instance);
	m_records.push_back(record);
	return slot;
}

void Batch::faces(u32 slot, Boxes::Run run, const aabb3f &box)
{
	// (a face a quad, six indices: the run's first face is the command's first index, the shader reads its slot)
	if (!run.count)
		return;
	m_commands.push_back({ run.count * 6, 1, m_faces.index + run.first * 6, (s32)m_faces.vertex, slot });
	boxed(box);
	m_triangles[0] += run.count * 2;
}

void Batch::smooth(u32 slot)
{
	m_commands.push_back({ m_smooth.indices, 1, m_smooth.index, (s32)m_smooth.vertex, slot });
	// (its slot's box)
	m_command_boxes.insert(m_command_boxes.end(), m_boxes.begin() + (size_t)slot * 8, m_boxes.begin() + (size_t)slot * 8 + 8);
	m_triangles[1] += m_smooth.indices / 3;
}

void Batch::crowns(u32 slot, const std::vector<ArenaRun> &runs, const aabb3f &box)
{
	for (const ArenaRun &r : runs) {
		m_commands.push_back({ r.count, 1, r.first_index, r.base_vertex, slot });
		boxed(box);
		m_triangles[2] += r.count / 3;
	}
}

void Batch::boxed(const aabb3f &box)
{
	m_command_boxes.insert(m_command_boxes.end(), { box.MinEdge.X, box.MinEdge.Y, box.MinEdge.Z, 0.f, box.MaxEdge.X,
		box.MaxEdge.Y, box.MaxEdge.Z, 0.f });
}

void Batch::upload()
{
	m_set = (m_set + 1) % SETS;
	Buffers &b = m_sets[m_set];
	const auto write = [&](u32 &buffer, size_t &have, const void *data, size_t bytes) {
		if (!bytes)
			return;
		ensure(buffer, have, bytes);
		m_driver->writeGpuBuffer(buffer, 0, data, bytes);
	};
	write(b.instances, b.instances_n, m_instances.data(), m_instances.size() * sizeof(m_instances[0]));
	write(b.records, b.records_n, m_records.data(), m_records.size() * sizeof(m_records[0]));
	write(b.commands, b.commands_n, m_commands.data(), m_commands.size() * sizeof(m_commands[0]));
	write(b.boxes, b.boxes_n, m_boxes.data(), m_boxes.size() * sizeof(float));
	write(b.command_boxes, b.command_boxes_n, m_command_boxes.data(), m_command_boxes.size() * sizeof(float));
	// what's asked of the GPU, every pass together, before its cull (the GPU's own count: gputime's "Triangles submitted")
	trace::count("Far view: triangles asked, boxes [#]", (double)m_triangles[0], trace::Fold::Sum);
	trace::count("Far view: triangles asked, smooth [#]", (double)m_triangles[1], trace::Fold::Sum);
	trace::count("Far view: triangles asked, crowns [#]", (double)m_triangles[2], trace::Fold::Sum);
}

Batch::Frame Batch::frame() const
{
	const Buffers &b = m_sets[m_set];
	return { .instances = b.instances, .boxes = b.boxes, .commands = b.commands, .command_boxes = b.command_boxes };
}

void Batch::draw(const Call &call)
{
	if (!call.count)
		return;
	const Buffers &b = m_sets[m_set];
	GL.BindBufferBase(GL.SHADER_STORAGE_BUFFER, RECORDS_BINDING, b.records);
	// (the shapes on a unit no material uses, Irrlicht's active unit as it was: its cache knows it)
	int active = 0;
	GL.GetIntegerv(GL.ACTIVE_TEXTURE, &active);
	GL.ActiveTexture(GL.TEXTURE0 + Shapes::UNIT);
	GL.BindTexture(GL.TEXTURE_BUFFER, m_shapes.texture());
	GL.ActiveTexture((unsigned)active);
	m_driver->drawFarIndirect(b.commands, call.first, call.count, b.instances);
}

void Batch::ensure(u32 &buffer, size_t &have, size_t bytes)
{
	if (buffer && have >= bytes)
		return;
	if (buffer)
		m_driver->removeGpuBuffer(buffer);
	have = std::max(bytes, have * 2);
	buffer = m_driver->addGpuBuffer(have, video::IVideoDriver::E_GPU_BUFFER_START::Undefined);
}

namespace {

video::IVideoDriver::SNearRange put(video::IVideoDriver *driver, const scene::SMeshBufferLightMap &mesh)
{
	std::vector<PackedVertex> vertices;
	vertices.reserve(mesh.Vertices->Data.size());
	for (const Vertex &v : mesh.Vertices->Data)
		vertices.push_back(packed(v));
	const std::vector<u16> &indices = mesh.Indices->Data;
	return driver->putFar(vertices.data(), (u32)vertices.size(), indices.data(), (u32)indices.size());
}

} // namespace

} // namespace far
