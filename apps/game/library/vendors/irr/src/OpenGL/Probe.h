// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "Common.h"

namespace video
{

/*
	Terraverse (2026-12-23): shaders drawn to ask what the depth drawn so far hides, not to colour anything
	(IVideoDriver::addProbe, runProbe): drawn with no vertex attributes (each vertex from gl_VertexID and
	gl_InstanceID), depth-tested against what's there and writing none, no colour, the depth clamped to its range (so
	what lies past the far plane is tested as on it), its back faces culled (front: clockwise, as Irrlicht's); what a fragment that passes writes to its buffers is
	the answer. The far view asks which of its tiles show a pixel (far/batch/seen.h). The driver's
	(COpenGL3DriverBase owns one): its GL state through the driver's cache, on the main thread.
*/
class Probe
{
public:
	explicit Probe(COpenGL3CacheHandler &cache);
	~Probe();
	Probe(const Probe &) = delete;
	Probe &operator=(const Probe &) = delete;

	// A program from a vertex and a fragment shader's sources (each its own #version); throws with the log if it won't
	static GLuint program(const char *vertex, const char *fragment);
	// `vertices` × `instances` drawn, a triangle strip each instance, buffer i at SSBO binding i, `params` vec4s at uniform location 0 on
	void run(GLuint program, const u32 *buffers, u32 bufferCount, const f32 *params, u32 paramVec4s, u32 vertices,
			u32 instances);

private:
	COpenGL3CacheHandler &m_cache;
	GLuint m_vao = 0; // none of its attributes enabled: what every probe draws with
};

} // namespace video
