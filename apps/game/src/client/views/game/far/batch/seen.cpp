// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/batch/seen.h"
#include <algorithm>
#include <cstring>

namespace far {

namespace {

constexpr u32 GROUP = 64;
u32 groups(u32 n) { return (n + GROUP - 1) / GROUP; }

// Each command's box, a strip of its 14 corners (every face, from gl_VertexID's bit in each axis's mask), placed by its
// slot's instance, as the camera sees it
const char *const BOX = R"(#version 430
layout(location = 0) uniform vec4 params[4]; // the camera's view and projection
layout(std430, binding = 0) readonly buffer Instances { float instances[]; }; // SInstance: world[16], light
layout(std430, binding = 1) readonly buffer Boxes { vec4 boxes[]; };          // a command's min, max
layout(std430, binding = 3) readonly buffer Commands { uint commands[]; };    // DrawElementsIndirectCommand
flat out uint command;
void main()
{
	uint c = uint(gl_InstanceID), w = commands[c * 5u + 4u] * 17u;
	if (commands[c * 5u + 1u] == 0u) { // (hidden already: none of it drawn)
		gl_Position = vec4(0.0, 0.0, 2.0, 1.0);
		command = c;
		return;
	}
	mat4 world = mat4(
		vec4(instances[w + 0u], instances[w + 1u], instances[w + 2u], instances[w + 3u]),
		vec4(instances[w + 4u], instances[w + 5u], instances[w + 6u], instances[w + 7u]),
		vec4(instances[w + 8u], instances[w + 9u], instances[w + 10u], instances[w + 11u]),
		vec4(instances[w + 12u], instances[w + 13u], instances[w + 14u], instances[w + 15u]));
	uint b = 1u << uint(gl_VertexID);
	vec3 corner = vec3((0x287au & b) != 0u, (0x02afu & b) != 0u, (0x31e3u & b) != 0u);
	// (its faces outward clockwise, as Irrlicht's meshes, so only those toward the camera are drawn; a mirrored tile's
	// instance turns them, and its box mirrored in x turns them back)
	if (determinant(mat3(world)) < 0.0)
		corner.x = 1.0 - corner.x;
	vec3 at = mix(boxes[c * 2u].xyz, boxes[c * 2u + 1u].xyz, corner);
	gl_Position = mat4(params[0], params[1], params[2], params[3]) * world * vec4(at, 1.0);
	command = c;
}
)";
// A pixel of it the depth didn't hide (tested before this runs): its command seen
const char *const MARK = R"(#version 430
layout(early_fragment_tests) in;
flat in uint command;
layout(std430, binding = 2) buffer Marks { uint marks[]; };
void main()
{
	if (marks[command] == 0u) // (a read is cheaper than every pixel's write)
		marks[command] = 1u;
}
)";
// Each command not seen set to no instances, unless its box crosses the camera's near plane
const char *const APPLY = R"(#version 430
layout(local_size_x = 64) in;
layout(location = 0) uniform vec4 params[5]; // the camera's view and projection; (commands, 0, 0, 0)
layout(std430, binding = 0) readonly buffer Instances { float instances[]; };
layout(std430, binding = 1) readonly buffer Boxes { vec4 boxes[]; };
layout(std430, binding = 2) buffer Commands { uint commands[]; }; // DrawElementsIndirectCommand
layout(std430, binding = 3) readonly buffer Marks { uint marks[]; };
void main()
{
	uint c = gl_GlobalInvocationID.x;
	if (c >= uint(params[4].x) || commands[c * 5u + 1u] == 0u)
		return;
	if (marks[c] != 0u)
		return;
	uint w = commands[c * 5u + 4u] * 17u;
	mat4 world = mat4(
		vec4(instances[w + 0u], instances[w + 1u], instances[w + 2u], instances[w + 3u]),
		vec4(instances[w + 4u], instances[w + 5u], instances[w + 6u], instances[w + 7u]),
		vec4(instances[w + 8u], instances[w + 9u], instances[w + 10u], instances[w + 11u]),
		vec4(instances[w + 12u], instances[w + 13u], instances[w + 14u], instances[w + 15u]));
	mat4 m = mat4(params[0], params[1], params[2], params[3]) * world;
	vec3 lo = boxes[c * 2u].xyz, hi = boxes[c * 2u + 1u].xyz;
	for (int k = 0; k < 8; k++) {
		vec4 p = m * vec4(mix(lo, hi, vec3(k & 1, (k >> 1) & 1, (k >> 2) & 1)), 1.0);
		if (p.w <= 1e-4 || p.z < -p.w)
			return; // across the near plane: its box can't say, drawn
	}
	commands[c * 5u + 1u] = 0u;
}
)";
const char *const CLEAR = R"(#version 430
layout(local_size_x = 64) in;
layout(location = 0) uniform vec4 params[1]; // (commands, 0, 0, 0)
layout(std430, binding = 0) writeonly buffer Marks { uint marks[]; };
void main()
{
	uint i = gl_GlobalInvocationID.x;
	if (i < uint(params[0].x))
		marks[i] = 0u;
}
)";

} // namespace

Seen::Seen(Opts o) :
	m_driver(o.driver),
	m_probe(m_driver->addProbe(BOX, MARK)),
	m_apply(m_driver->addCompute(APPLY)),
	m_clear(m_driver->addCompute(CLEAR))
{
}

Seen::~Seen()
{
	if (m_marks)
		m_driver->removeGpuBuffer(m_marks);
	for (const u32 program : { m_probe, m_apply, m_clear })
		m_driver->removeCompute(program);
}

void Seen::hide(const Hide &h)
{
	if (!h.count)
		return;
	const size_t bytes = (size_t)h.count * sizeof(u32);
	if (!m_marks || m_marks_n < bytes) {
		if (m_marks)
			m_driver->removeGpuBuffer(m_marks);
		m_marks_n = std::max(bytes, m_marks_n * 2);
		m_marks = m_driver->addGpuBuffer(m_marks_n, video::IVideoDriver::E_GPU_BUFFER_START::Undefined);
	}
	const f32 count[4] = { (f32)h.count, 0, 0, 0 };
	m_driver->runCompute(m_clear, &m_marks, 1, count, 1, groups(h.count));
	f32 params[20] = {};
	std::memcpy(params, h.view_projection.pointer(), 16 * sizeof(f32));
	const u32 drawn[] = { h.instances, h.boxes, m_marks, h.commands };
	m_driver->runProbe(m_probe, drawn, 4, params, 4, 14, h.count);
	params[16] = (f32)h.count;
	const u32 applied[] = { h.instances, h.boxes, h.commands, m_marks };
	m_driver->runCompute(m_apply, applied, 4, params, 5, groups(h.count));
}

} // namespace far
