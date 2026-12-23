// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/batch/cull.h"
#include "src/engine/platform/base/constants.h"
#include <mt_opengl.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace far {

namespace {

// GL's names this file uses that mt_opengl spells privately
namespace gl {
constexpr unsigned TEXTURE_2D = 0x0DE1, TEXTURE_WIDTH = 0x1000, TEXTURE_HEIGHT = 0x1001, R32F = 0x822E,
				   TEXTURE_MIN_FILTER = 0x2801, TEXTURE_MAG_FILTER = 0x2800, NEAREST = 0x2600,
				   NEAREST_MIPMAP_NEAREST = 0x2700, TEXTURE_COMPARE_MODE = 0x884C, NONE = 0, WRITE_ONLY = 0x88B9,
				   DRAW_FRAMEBUFFER = 0x8CA9, DRAW_FRAMEBUFFER_BINDING = 0x8CA6, DEPTH_ATTACHMENT = 0x8D00,
				   ATTACHMENT_OBJECT_TYPE = 0x8CD0, ATTACHMENT_OBJECT_NAME = 0x8CD1, TEXTURE = 0x1702, SAMPLES = 0x80A9,
				   TEXTURE_BINDING_2D = 0x8069, TEXTURE_2D_MULTISAMPLE = 0x9100, TEXTURE_BINDING_2D_MULTISAMPLE = 0x9104, SHADER_IMAGE_ACCESS_BARRIER_BIT = 0x20, TEXTURE_FETCH_BARRIER_BIT = 0x08;
}

// A unit no material uses (Irrlicht's are 0..5; the shapes' is 7)
constexpr unsigned UNIT = 6;
constexpr u32 GROUP = 64;
// further than this between frames, the camera's offset stepped (or it was moved): last frame's depth isn't this one's
constexpr float JUMP = 50 * BS;

// Each texel the farthest of the 2×2 of the level under it (3 across or down at an odd size's last: none's left out)
const char *const PYRAMID = R"(#version 430
layout(local_size_x = 64) in;
layout(location = 0) uniform vec4 params[2]; // the source's size, this level's; the source's level
layout(binding = 6) uniform sampler2D source;
layout(r32f, binding = 0) writeonly uniform image2D level;
void main()
{
	ivec2 size = ivec2(params[0].zw), from = ivec2(params[0].xy);
	int i = int(gl_GlobalInvocationID.x);
	if (i >= size.x * size.y)
		return;
	ivec2 at = ivec2(i % size.x, i / size.x);
	float far = 0.0;
	// its 2×2, and the third row or column too where the one under it is odd and this is its last
	ivec2 most = ivec2(at.x * 2 + 2 == from.x - 1 ? 3 : 2, at.y * 2 + 2 == from.y - 1 ? 3 : 2);
	for (int y = 0; y < most.y; y++)
		for (int x = 0; x < most.x; x++)
			far = max(far, texelFetch(source, min(at * 2 + ivec2(x, y), from - 1), int(params[1].x)).r);
	imageStore(level, at, vec4(far));
}
)";


// The same, the first level from a multisampled depth: the farthest of every sample (MSAA's: fsaa)
const char *const PYRAMID_MS = R"(#version 430
layout(local_size_x = 64) in;
layout(location = 0) uniform vec4 params[2]; // the source's size, this level's; its samples
layout(binding = 6) uniform sampler2DMS source;
layout(r32f, binding = 0) writeonly uniform image2D level;
void main()
{
	ivec2 size = ivec2(params[0].zw), from = ivec2(params[0].xy);
	int i = int(gl_GlobalInvocationID.x);
	if (i >= size.x * size.y)
		return;
	ivec2 at = ivec2(i % size.x, i / size.x);
	int samples = int(params[1].y);
	float far = 0.0;
	ivec2 most = ivec2(at.x * 2 + 2 == from.x - 1 ? 3 : 2, at.y * 2 + 2 == from.y - 1 ? 3 : 2);
	for (int y = 0; y < most.y; y++)
		for (int x = 0; x < most.x; x++) {
			ivec2 p = min(at * 2 + ivec2(x, y), from - 1);
			for (int s = 0; s < samples; s++)
				far = max(far, texelFetch(source, p, s).r);
		}
	imageStore(level, at, vec4(far));
}
)";

// Each command's tile's box, as last frame's camera saw it, against the pyramid: hidden, its instances none
const char *const CULL = R"(#version 430
layout(local_size_x = 64) in;
// last frame's view and projection; (first command, count, the depth's width, height); (levels, by the near world's
// cover (1) or behind the land (0), counts what's tested (1), counts what's hidden (1))
layout(location = 0) uniform vec4 params[6];
layout(binding = 6) uniform sampler2D pyramid;
layout(std430, binding = 0) readonly buffer Instances { float instances[]; }; // SInstance: world[16], light
layout(std430, binding = 1) readonly buffer Boxes { vec4 boxes[]; };          // a slot's min, max
layout(std430, binding = 2) buffer Commands { uint commands[]; };             // DrawElementsIndirectCommand
layout(std430, binding = 3) buffer Counts { uint counts[]; };                 // tested, hidden
void main()
{
	uint i = gl_GlobalInvocationID.x;
	if (i >= uint(params[4].y))
		return;
	uint c = uint(params[4].x) + i;
	bool cover = params[5].y > 0.5;
	if (commands[c * 5u + 1u] == 0u)
		return; // (hidden already)
	uint slot = commands[c * 5u + 4u];
	uint w = slot * 17u;
	mat4 world = mat4(
		vec4(instances[w + 0u], instances[w + 1u], instances[w + 2u], instances[w + 3u]),
		vec4(instances[w + 4u], instances[w + 5u], instances[w + 6u], instances[w + 7u]),
		vec4(instances[w + 8u], instances[w + 9u], instances[w + 10u], instances[w + 11u]),
		vec4(instances[w + 12u], instances[w + 13u], instances[w + 14u], instances[w + 15u]));
	mat4 m = mat4(params[0], params[1], params[2], params[3]) * world;
	vec3 lo = boxes[slot * 2u].xyz, hi = boxes[slot * 2u + 1u].xyz;
	vec2 least = vec2(1e9), most = vec2(-1e9);
	float nearest = 1.0;
	for (int k = 0; k < 8; k++) {
		vec4 p = m * vec4(mix(lo, hi, vec3(k & 1, (k >> 1) & 1, (k >> 2) & 1)), 1.0);
		if (p.w <= 1e-4 || p.z < -p.w)
			return; // across last frame's near plane: drawn
		vec3 n = p.xyz / p.w;
		least = min(least, n.xy);
		most = max(most, n.xy);
		nearest = min(nearest, n.z * 0.5 + 0.5);
	}
	if (any(lessThan(least, vec2(-1.0))) || any(greaterThan(most, vec2(1.0))))
		return; // partly off last frame's screen: what's there unknown, drawn
	if (params[5].z > 0.5)
		atomicAdd(counts[0], 1u);
	vec2 depth = params[4].zw;
	vec2 a = (least * 0.5 + 0.5) * depth, b = (most * 0.5 + 0.5) * depth;
	// the level where it spans at most two texels each way (a level's texel covers 2^(level+1) of the depth's pixels)
	float extent = max(max(b.x - a.x, b.y - a.y), 1.0);
	int level = clamp(int(ceil(log2(extent))) - 1, 0, int(params[5].x) - 1);
	float scale = exp2(float(level + 1));
	ivec2 size = textureSize(pyramid, level);
	ivec2 t0 = clamp(ivec2(floor(a / scale)), ivec2(0), size - 1), t1 = clamp(ivec2(floor(b / scale)), ivec2(0), size - 1);
	float far = 0.0;
	for (int y = t0.y; y <= t1.y; y++)
		for (int x = t0.x; x <= t1.x; x++)
			far = max(far, texelFetch(pyramid, ivec2(x, y), level).r);
	// (the near world's depth is its camera's: what's under it is hidden whatever its depth, where it has any)
	if (cover ? far < 1.0 - 1e-6 : nearest > far + 1e-6) {
		commands[c * 5u + 1u] = 0u;
		if (params[5].w > 0.5)
			atomicAdd(counts[1], 1u);
	}
}
)";

// a texture bound on UNIT for a call, what was there put back after
struct OnUnit
{
	explicit OnUnit(unsigned texture, bool multisampled = false) :
		target(multisampled ? gl::TEXTURE_2D_MULTISAMPLE : gl::TEXTURE_2D)
	{
		GL.GetIntegerv(GL.ACTIVE_TEXTURE, &active);
		GL.ActiveTexture(GL.TEXTURE0 + UNIT);
		GL.GetIntegerv(multisampled ? gl::TEXTURE_BINDING_2D_MULTISAMPLE : gl::TEXTURE_BINDING_2D, &was);
		GL.BindTexture(target, texture);
	}
	~OnUnit()
	{
		GL.ActiveTexture(GL.TEXTURE0 + UNIT);
		GL.BindTexture(target, (unsigned)was);
		GL.ActiveTexture((unsigned)active);
	}
	OnUnit(const OnUnit &) = delete;
	OnUnit &operator=(const OnUnit &) = delete;
	unsigned target;
	int active = 0, was = 0;
};

u32 groups(u32 n) { return (n + GROUP - 1) / GROUP; }

} // namespace

Cull::Cull(Opts o) :
	m_driver(o.driver),
	m_pyramid_program(m_driver->addCompute(PYRAMID)),
	m_pyramid_ms_program(m_driver->addCompute(PYRAMID_MS)),
	m_cull_program(m_driver->addCompute(CULL)),
	m_counts({})
{
	for (u32 &b : m_counts)
		b = m_driver->addGpuBuffer(2 * sizeof(u32), video::IVideoDriver::E_GPU_BUFFER_START::Zeroed);
}

Cull::~Cull()
{
	for (Pyramid &p : m_pyramids)
		if (p.texture)
			GL.DeleteTextures(1, &p.texture);
	for (const u32 b : m_counts)
		m_driver->removeGpuBuffer(b);
	m_driver->removeCompute(m_cull_program);
	m_driver->removeCompute(m_pyramid_ms_program);
	m_driver->removeCompute(m_pyramid_program);
}

void Cull::hide(const Hide &h)
{
	// a frame in SAMPLE counted, into the buffer the one before last used (its counts read by now, mostly)
	m_frame++;
	const bool counting = m_frame % SAMPLE == 0;
	const u32 counts_buffer = m_counts[(m_frame / SAMPLE) % m_counts.size()];
	if (counting) {
		u32 counts[2];
		if (m_driver->readGpuBuffer(counts_buffer, counts, sizeof(counts))) {
			m_tested = counts[0];
			m_hidden = counts[1];
		}
	}
	if (!h.count)
		return;
	if (counting) {
		const u32 zero[2] = { 0, 0 };
		m_driver->writeGpuBuffer(counts_buffer, 0, zero, sizeof(zero));
	}
	bool first = true;
	for (const Depth which : { Depth::Land, Depth::Near }) {
		const Pyramid &p = m_pyramids[(size_t)which];
		if (!p.kept || h.eye.getDistanceFrom(p.eye) > JUMP)
			continue;
		f32 params[24] = {};
		std::memcpy(params, p.view_projection.pointer(), 16 * sizeof(f32));
		params[16] = (f32)h.first, params[17] = (f32)h.count;
		params[18] = (f32)p.depth_width, params[19] = (f32)p.depth_height;
		params[20] = (f32)p.levels, params[21] = which == Depth::Near ? 1.f : 0.f, params[22] = first && counting ? 1.f : 0.f;
		params[23] = counting ? 1.f : 0.f;
		const OnUnit on(p.texture);
		const u32 buffers[] = { h.instances, h.boxes, h.commands, counts_buffer };
		m_driver->runCompute(m_cull_program, buffers, 4, params, 6, groups(h.count));
		first = false;
	}
	if (counting)
		m_driver->beginReadGpuBuffer(counts_buffer);
}

void Cull::keep(Depth which, const core::matrix4 &view_projection, v3f eye)
{
	Pyramid &p = m_pyramids[(size_t)which];
	p.kept = false;
	// the depth as a texture, if the land's drawn into one
	int framebuffer = 0, samples = 0, type = 0, depth = 0;
	GL.GetIntegerv(gl::DRAW_FRAMEBUFFER_BINDING, &framebuffer);
	GL.GetIntegerv(gl::SAMPLES, &samples);
	if (!framebuffer)
		return;
	const bool multisampled = samples > 0;
	GL.GetFramebufferAttachmentParameteriv(gl::DRAW_FRAMEBUFFER, gl::DEPTH_ATTACHMENT, gl::ATTACHMENT_OBJECT_TYPE, &type);
	if (type != (int)gl::TEXTURE)
		return;
	GL.GetFramebufferAttachmentParameteriv(gl::DRAW_FRAMEBUFFER, gl::DEPTH_ATTACHMENT, gl::ATTACHMENT_OBJECT_NAME, &depth);
	int width = 0, height = 0;
	{
		const OnUnit on((unsigned)depth, multisampled);
		GL.GetTexLevelParameteriv(on.target, 0, gl::TEXTURE_WIDTH, &width);
		GL.GetTexLevelParameteriv(on.target, 0, gl::TEXTURE_HEIGHT, &height);
	}
	if (width < 2 || height < 2)
		return;
	size(p, (u32)width, (u32)height);

	// level by level, each from the one under it (the first from the depth)
	u32 from_w = p.depth_width, from_h = p.depth_height, w = p.width, h = p.height;
	for (u32 level = 0; level < p.levels; level++) {
		const bool first = level == 0;
		const OnUnit on(first ? (unsigned)depth : p.texture, first && multisampled);
		GL.BindImageTexture(0, p.texture, (int)level, false, 0, gl::WRITE_ONLY, gl::R32F);
		const f32 params[8] = { (f32)from_w, (f32)from_h, (f32)w, (f32)h, first ? 0.f : (f32)(level - 1), (f32)samples, 0, 0 };
		m_driver->runCompute(first && multisampled ? m_pyramid_ms_program : m_pyramid_program, nullptr, 0, params, 2, groups(w * h));
		GL.MemoryBarrier(gl::SHADER_IMAGE_ACCESS_BARRIER_BIT | gl::TEXTURE_FETCH_BARRIER_BIT);
		from_w = w, from_h = h;
		w = std::max(1u, (w + 1) / 2), h = std::max(1u, (h + 1) / 2);
	}
	GL.BindImageTexture(0, 0, 0, false, 0, gl::WRITE_ONLY, gl::R32F);
	p.view_projection = view_projection;
	p.eye = eye;
	p.kept = true;
}

void Cull::size(Pyramid &p, u32 width, u32 height)
{
	if (p.texture && width == p.depth_width && height == p.depth_height)
		return;
	if (p.texture)
		GL.DeleteTextures(1, &p.texture);
	p.depth_width = width, p.depth_height = height;
	p.width = (width + 1) / 2, p.height = (height + 1) / 2;
	p.levels = 1 + (u32)std::floor(std::log2((double)std::max(p.width, p.height)));
	GL.GenTextures(1, &p.texture);
	const OnUnit on(p.texture);
	GL.TexStorage2D(gl::TEXTURE_2D, (int)p.levels, gl::R32F, (int)p.width, (int)p.height);
	GL.TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, (int)gl::NEAREST_MIPMAP_NEAREST);
	GL.TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, (int)gl::NEAREST);
}

} // namespace far
