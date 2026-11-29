// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/host/edge_glow.h"
#include "src/shared/platform/system/log.h"

#ifdef __linux__

#include "src/client/app/shell/host/gl_restore.h"
#include "src/client/app/shell/host/gpu_programs.h"
#include <mt_opengl.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace shell {

namespace {
// How deep a strip of the game is read, in device pixels: enough to settle a ragged edge.
constexpr u32 STRIP = 16;
// How many colours along the edge the glow is made of.
constexpr u32 BANDS = 64;
// How far each frame moves the glow toward what's there now: about a third of a second to settle.
constexpr float EASE = 0.1f;
// How solid it is at the edge, how much of that the far side keeps (the whole panel is tinted, as
// the world tints the hotbar's glass), and how far the fade reaches, as a share of the panel.
constexpr float STRENGTH = 0.9f;
constexpr float FLOOR = 0.55f;
constexpr float REACH = 0.7f;
constexpr float REACH_MOST = 600.f;

// The strip, averaged into BANDS colours along its length (`corner.x`), blurred along it, and
// held to a tint: never brighter than the night's lift wants, a little of its colour taken out.
const char *GATHER = R"(
uniform sampler2D strip;
uniform float lod;
uniform int vertical;
in vec2 corner;
out vec4 colour;
vec3 at(float t)
{
	t = clamp(t, 0.0, 1.0);
	return textureLod(strip, vertical == 1 ? vec2(0.5, t) : vec2(t, 0.5), lod).rgb;
}
void main()
{
	const float step = 1.0 / 64.0;
	float t = corner.x;
	vec3 c = at(t) * 0.3 + (at(t - step) + at(t + step)) * 0.22 + (at(t - 2.0 * step) + at(t + 2.0 * step)) * 0.13;
	float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
	c = mix(vec3(l), c, 0.85);
	c *= min(1.0, 0.5 / max(l, 0.001)); // a sunlit field, a star: a tint, never a glare
	colour = vec4(c, 1.0);
}
)";
// The eased colours over the panel (`panel`: GL's pixels, x0, y0, x1, y1), fading from the edge.
const char *GLOW = R"(
uniform sampler2D bands;
uniform vec4 panel;
uniform int vertical;
uniform float reach;
uniform float strength;
uniform float floor_;
in vec2 corner;
out vec4 colour;
void main()
{
	vec2 p = gl_FragCoord.xy;
	float t = vertical == 1 ? (p.y - panel.y) / (panel.w - panel.y) : (p.x - panel.x) / (panel.z - panel.x);
	float d = vertical == 1 ? p.x - panel.x : panel.w - p.y;
	float f = 1.0 - smoothstep(0.0, reach, d);
	float a = strength * mix(floor_, 1.0, f * f);
	colour = vec4(texture(bands, vec2(t, 0.5)).rgb * a, a); // (premultiplied)
}
)";

struct Target
{
	GLuint texture = 0, fbo = 0;
};
void make(Target &t, u32 w, u32 h, bool mipmaps);
void release(Target &t);
} // namespace

struct EdgeGlow::Impl
{
	GLuint gather = 0, glow = 0, vao = 0;
	Target strip, bands;
	u32 strip_w = 0, strip_h = 0;
	bool fresh = true; // the bands hold nothing yet: the first gather fills them, not eases
	std::string off;   // why it can't, once it's found it can't

	void stop(const std::string &why)
	{
		off = why;
		errorstream << "shell: the debugger's edge glow is off: " << why << std::endl;
	}
};

EdgeGlow::EdgeGlow() : m(std::make_unique<Impl>())
{
	const char *version = (const char *)GL.GetString(GL_VERSION);
	const bool es = version && std::strstr(version, "OpenGL ES");
	std::string failed;
	m->gather = GpuPrograms::program(es, GATHER, failed);
	m->glow = m->gather ? GpuPrograms::program(es, GLOW, failed) : 0;
	if (!m->glow) {
		m->stop(failed);
		return;
	}
	GL.GenVertexArrays(1, &m->vao);
	make(m->bands, BANDS, 1, false);
}

EdgeGlow::~EdgeGlow()
{
	release(m->strip);
	release(m->bands);
	if (m->vao)
		GL.DeleteVertexArrays(1, &m->vao);
	for (GLuint p : { m->gather, m->glow })
		if (p)
			GL.DeleteProgram(p);
}

void EdgeGlow::draw(core::dimension2du window, core::recti panel, Side side)
{
	Impl &g = *m;
	const s32 W = window.Width, H = window.Height;
	if (!g.off.empty() || panel.getWidth() <= 0 || panel.getHeight() <= 0)
		return;
	const bool vertical = side == Side::Right;
	// GL counts from the window's bottom-left. The game ends where the panel starts.
	const s32 px0 = panel.UpperLeftCorner.X, px1 = panel.LowerRightCorner.X;
	const s32 py0 = H - panel.LowerRightCorner.Y, py1 = H - panel.UpperLeftCorner.Y;
	const s32 game = vertical ? px0 : H - py1; // how much game there is across the edge
	if (game <= 0)
		return;
	const u32 depth = std::min<u32>(STRIP, (u32)game);
	const u32 sw = vertical ? depth : (u32)W, sh = vertical ? (u32)H : depth;
	const s32 sx = vertical ? px0 - (s32)depth : 0, sy = vertical ? 0 : py1;

	GlRestore keep;
	GLint drawn = 0, read = 0;
	GL.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawn);
	GL.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
	GL.Disable(GL_DEPTH_TEST);
	GL.Disable(GL_CULL_FACE);
	GL.Disable(GL_SCISSOR_TEST);
	GL.Disable(GL_STENCIL_TEST);
	GL.BindVertexArray(g.vao);

	if (sw != g.strip_w || sh != g.strip_h) {
		make(g.strip, sw, sh, true);
		g.strip_w = sw;
		g.strip_h = sh;
		g.fresh = true;
	}
	while (GL.GetError() != GL_NO_ERROR) {} // (only the copy's own error below)
	// one to one: a multisampled frame resolves no other way; the mipmaps do the averaging
	GL.BindFramebuffer(GL_READ_FRAMEBUFFER, drawn);
	GL.BindFramebuffer(GL_DRAW_FRAMEBUFFER, g.strip.fbo);
	GL.BlitFramebuffer(sx, sy, sx + sw, sy + sh, 0, 0, sw, sh, GL_COLOR_BUFFER_BIT, GL_NEAREST);
	if (const GLenum e = GL.GetError(); e != GL_NO_ERROR) {
		g.stop("the frame won't copy (GL error " + std::to_string(e) + ")");
	} else {
		GL.ActiveTexture(GL_TEXTURE0);
		GL.BindTexture(GL_TEXTURE_2D, g.strip.texture);
		GL.GenerateMipmap(GL_TEXTURE_2D);

		// the strip into the bands, eased toward
		GL.BindFramebuffer(GL_FRAMEBUFFER, g.bands.fbo);
		GL.Viewport(0, 0, BANDS, 1);
		if (g.fresh) {
			GL.Disable(GL_BLEND);
		} else {
			GL.Enable(GL_BLEND);
			GL.BlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
			GL.BlendColor(0, 0, 0, EASE);
			GL.BlendFuncSeparate(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA, GL_ONE, GL_ZERO);
		}
		g.fresh = false;
		const float along = (float)(vertical ? sh : sw);
		GL.UseProgram(g.gather);
		GL.Uniform1i(GL.GetUniformLocation(g.gather, "strip"), 0);
		GL.Uniform1i(GL.GetUniformLocation(g.gather, "vertical"), vertical);
		GL.Uniform1f(GL.GetUniformLocation(g.gather, "lod"), std::max(std::log2(along / BANDS), std::log2((float)depth)));
		GL.Uniform4f(GL.GetUniformLocation(g.gather, "rect"), -1, -1, 1, 1);
		GL.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);

		// the bands over the panel, into the window
		GL.BindFramebuffer(GL_DRAW_FRAMEBUFFER, drawn);
		GL.Viewport(0, 0, W, H);
		GL.Enable(GL_BLEND);
		GL.BlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
		GL.BlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		GL.BindTexture(GL_TEXTURE_2D, g.bands.texture);
		GL.UseProgram(g.glow);
		const float across = (float)(vertical ? px1 - px0 : py1 - py0);
		GL.Uniform1i(GL.GetUniformLocation(g.glow, "bands"), 0);
		GL.Uniform1i(GL.GetUniformLocation(g.glow, "vertical"), vertical);
		GL.Uniform4f(GL.GetUniformLocation(g.glow, "panel"), (float)px0, (float)py0, (float)px1, (float)py1);
		GL.Uniform1f(GL.GetUniformLocation(g.glow, "reach"), std::min(across * REACH, REACH_MOST));
		GL.Uniform1f(GL.GetUniformLocation(g.glow, "strength"), STRENGTH);
		GL.Uniform1f(GL.GetUniformLocation(g.glow, "floor_"), FLOOR);
		GL.Uniform4f(GL.GetUniformLocation(g.glow, "rect"), (float)px0 / W * 2 - 1, (float)py0 / H * 2 - 1,
				(float)px1 / W * 2 - 1, (float)py1 / H * 2 - 1);
		GL.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	}
	GL.BindFramebuffer(GL_DRAW_FRAMEBUFFER, drawn);
	GL.BindFramebuffer(GL_READ_FRAMEBUFFER, read);
}

namespace {
// A texture `w` by `h` and a framebuffer drawing into it, made the first time.
void make(Target &t, u32 w, u32 h, bool mipmaps)
{
	if (!t.texture) {
		GL.GenTextures(1, &t.texture);
		GL.GenFramebuffers(1, &t.fbo);
	}
	GL.BindTexture(GL_TEXTURE_2D, t.texture);
	GL.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
	GL.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
	GL.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	GL.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	GL.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	GLint drawn = 0;
	GL.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawn);
	GL.BindFramebuffer(GL_FRAMEBUFFER, t.fbo);
	GL.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.texture, 0);
	GL.BindFramebuffer(GL_FRAMEBUFFER, drawn);
}

void release(Target &t)
{
	if (t.texture)
		GL.DeleteTextures(1, &t.texture);
	if (t.fbo)
		GL.DeleteFramebuffers(1, &t.fbo);
	t = {};
}
} // namespace

} // namespace shell

#else

namespace shell {

// TEMP(2026-11-28): the glow reads the frame through the GL the shell drives on Linux only so far
// (as gpu_canvas.h); elsewhere the panel is the night alone, and says so once.
struct EdgeGlow::Impl {};

EdgeGlow::EdgeGlow() : m(std::make_unique<Impl>())
{
	infostream << "shell: the debugger's edge glow is drawn on Linux only so far" << std::endl;
}
EdgeGlow::~EdgeGlow() = default;
void EdgeGlow::draw(core::dimension2du, core::recti, Side) {}

} // namespace shell

#endif
