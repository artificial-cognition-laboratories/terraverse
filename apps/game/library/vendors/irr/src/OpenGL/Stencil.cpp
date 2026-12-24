// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "Stencil.h"
#include "Driver.h"
#include "COpenGLCoreCacheHandler.h"
#include <mt_opengl.h>
#include <stdexcept>
#include <string>

namespace video
{

namespace
{
constexpr GLuint FIRST = 1, SECOND = 2; // the passes' bits
// a triangle past the screen's corners, on the depth's far end
const char *const VERTEX = R"(#version 330 core
void main()
{
	vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2)) * 2.0 - 1.0;
	gl_Position = vec4(p, 1.0, 1.0);
}
)";
const char *const FRAGMENT = R"(#version 330 core
void main()
{
	gl_FragDepth = 1.0;
}
)";
GLuint compiled(GLenum kind, const char *source);
} // namespace

Stencil::Stencil(COpenGL3CacheHandler &cache) :
		m_cache(cache)
{
	const GLuint vertex = compiled(GL_VERTEX_SHADER, VERTEX), fragment = compiled(GL_FRAGMENT_SHADER, FRAGMENT);
	m_program = GL.CreateProgram();
	GL.AttachShader(m_program, vertex);
	GL.AttachShader(m_program, fragment);
	GL.LinkProgram(m_program);
	GL.DeleteShader(vertex);
	GL.DeleteShader(fragment);
	GLint ok = 0;
	GL.GetProgramiv(m_program, GL_LINK_STATUS, &ok);
	if (!ok)
		throw std::runtime_error("stencil: its depth reset didn't link");
	GL.GenVertexArrays(1, &m_vao);
}

Stencil::~Stencil()
{
	GL.DeleteVertexArrays(1, &m_vao);
	GL.DeleteProgram(m_program);
}

u32 Stencil::bits()
{
	GLint framebuffer = 0, type = 0, size = 0;
	GL.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);
	if (!framebuffer) {
		GL.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_STENCIL, GL_FRAMEBUFFER_ATTACHMENT_STENCIL_SIZE, &size);
		return (u32)size;
	}
	GL.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &type);
	if (type == GL_NONE)
		return 0;
	GL.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_FRAMEBUFFER_ATTACHMENT_STENCIL_SIZE, &size);
	return (u32)size;
}

void Stencil::mark(bool on)
{
	if (!on) {
		GL.Disable(GL_STENCIL_TEST);
		return;
	}
	GL.StencilMask(0xff);
	GL.ClearStencil(0);
	GL.Clear(GL_STENCIL_BUFFER_BIT);
	GL.Enable(GL_STENCIL_TEST);
	GL.StencilFunc(GL_ALWAYS, FIRST, 0xff);
	// (marked where it's drawn: past the depth test, so what's hidden isn't)
	GL.StencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
}

void Stencil::onlyUnmarked(bool on)
{
	if (!on) {
		GL.Disable(GL_STENCIL_TEST);
		return;
	}
	GL.Enable(GL_STENCIL_TEST);
	GL.StencilFunc(GL_EQUAL, 0, 0xff);
	GL.StencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
}

void Stencil::onlyUnmarkedMarking(bool on)
{
	if (!on) {
		GL.Disable(GL_STENCIL_TEST);
		GL.StencilMask(0xff);
		return;
	}
	GL.Enable(GL_STENCIL_TEST);
	// (the first's bit clear; drawn, the second's set: its reference's, written through its mask)
	GL.StencilFunc(GL_EQUAL, SECOND, FIRST);
	GL.StencilMask(SECOND);
	GL.StencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
}

void Stencil::depthResetUnmarked()
{
	// (through the cache, which the next material's states are set against)
	m_cache.setProgram(m_program);
	m_cache.setColorMask(ECP_NONE);
	m_cache.setDepthTest(true);
	m_cache.setDepthFunc(GL_ALWAYS);
	m_cache.setDepthMask(true);
	m_cache.setCullFace(false);
	// (by the first's mark alone: what a second pass drew is put back too)
	GL.Enable(GL_STENCIL_TEST);
	GL.StencilFunc(GL_EQUAL, 0, FIRST);
	GL.StencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
	GLint vao = 0;
	GL.GetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
	GL.BindVertexArray(m_vao);
	GL.DrawArrays(GL_TRIANGLES, 0, 3);
	GL.BindVertexArray((GLuint)vao);
	onlyUnmarked(false);
	m_cache.setColorMask(ECP_ALL);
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
		GL.DeleteShader(shader);
		throw std::runtime_error("stencil: its depth reset's shader didn't compile");
	}
	return shader;
}
} // namespace

} // namespace video
