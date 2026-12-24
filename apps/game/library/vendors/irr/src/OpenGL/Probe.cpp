// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "Probe.h"
#include "Driver.h"
#include "COpenGLCoreCacheHandler.h"
#include <mt_opengl.h>
#include <stdexcept>
#include <string>

namespace video
{

namespace
{
GLuint compiled(GLenum kind, const char *source);
std::string logOf(GLuint of, bool program);
} // namespace

Probe::Probe(COpenGL3CacheHandler &cache) :
		m_cache(cache)
{
	GL.GenVertexArrays(1, &m_vao);
}

Probe::~Probe()
{
	GL.DeleteVertexArrays(1, &m_vao);
}

GLuint Probe::program(const char *vertex, const char *fragment)
{
	const GLuint v = compiled(GL_VERTEX_SHADER, vertex);
	GLuint f = 0;
	try {
		f = compiled(GL_FRAGMENT_SHADER, fragment);
	} catch (...) {
		GL.DeleteShader(v);
		throw;
	}
	const GLuint p = GL.CreateProgram();
	GL.AttachShader(p, v);
	GL.AttachShader(p, f);
	GL.LinkProgram(p);
	GL.DeleteShader(v);
	GL.DeleteShader(f);
	GLint ok = 0;
	GL.GetProgramiv(p, GL_LINK_STATUS, &ok);
	if (!ok) {
		const std::string log = logOf(p, true);
		GL.DeleteProgram(p);
		throw std::runtime_error("addProbe: the program didn't link: " + log);
	}
	return p;
}

void Probe::run(GLuint program, const u32 *buffers, u32 bufferCount, const f32 *params, u32 paramVec4s, u32 vertices,
		u32 instances)
{
	// (through the cache, which the next material's states are set against)
	m_cache.setProgram(program);
	m_cache.setColorMask(ECP_NONE);
	m_cache.setDepthTest(true);
	m_cache.setDepthFunc(GL_LEQUAL);
	m_cache.setDepthMask(false);
	m_cache.setCullFaceFunc(GL_BACK);
	m_cache.setCullFace(true);
	GL.Enable(OpenGLProcedures::DEPTH_CLAMP);
	for (u32 i = 0; i < bufferCount; i++)
		GL.BindBufferBase(GL_SHADER_STORAGE_BUFFER, i, buffers[i]);
	if (paramVec4s)
		GL.Uniform4fv(0, paramVec4s, params);
	GLint vao = 0;
	GL.GetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
	GL.BindVertexArray(m_vao);
	GL.DrawArraysInstanced(GL_TRIANGLE_STRIP, 0, (GLsizei)vertices, (GLsizei)instances);
	GL.BindVertexArray((GLuint)vao);
	// (what it wrote, seen by the compute and the draws after)
	GL.MemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
	for (u32 i = 0; i < bufferCount; i++)
		GL.BindBufferBase(GL_SHADER_STORAGE_BUFFER, i, 0);
	GL.Disable(OpenGLProcedures::DEPTH_CLAMP);
	m_cache.setColorMask(ECP_ALL);
	m_cache.setDepthMask(true);
}

namespace
{
GLuint compiled(GLenum kind, const char *source)
{
	const GLuint shader = GL.CreateShader(kind);
	GL.ShaderSource(shader, 1, &source, nullptr);
	GL.CompileShader(shader);
	GLint ok = 0;
	GL.GetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		const std::string log = logOf(shader, false);
		GL.DeleteShader(shader);
		throw std::runtime_error(std::string("addProbe: the ") + (kind == GL_VERTEX_SHADER ? "vertex" : "fragment")
				+ " shader didn't compile: " + log);
	}
	return shader;
}

std::string logOf(GLuint of, bool program)
{
	GLint length = 0;
	program ? GL.GetProgramiv(of, GL_INFO_LOG_LENGTH, &length) : GL.GetShaderiv(of, GL_INFO_LOG_LENGTH, &length);
	std::string log(std::max(length, 1), '\0');
	program ? GL.GetProgramInfoLog(of, length, nullptr, log.data()) : GL.GetShaderInfoLog(of, length, nullptr, log.data());
	return log;
}
} // namespace

} // namespace video
