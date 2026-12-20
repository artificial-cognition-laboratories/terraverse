// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/planetarium/bench/shadows.h"
#include "src/client/render/shaders/shader.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include <IRenderTarget.h>
#include <IVideoDriver.h>
#include <cmath>

namespace planetarium {

namespace {

constexpr u32 SIDE = 2048; // texels a side
// how much deeper than wide what's mapped is: the land ahead of the sun, and behind it
constexpr double DEEP = 3;
// how far behind the map's depth a point may stand and be lit, in its texels (its slopes' own steps)
constexpr double BIAS = 6;

using Vec = OrbitCamera::Vec;
Vec unit(const Vec &v);
Vec cross(const Vec &a, const Vec &b);
double dot(const Vec &a, const Vec &b);
// the frame's points to the map's: x and y across the sun's way over `half` each side of `middle`, depth along it
// over `deep`, nearest the sun least
core::matrix4 fromSun(const Vec &middle, const Vec &sun, double half, double deep);

} // namespace

struct Shadows::Uniforms : public IShaderUniformSetterRC
{
	float lift = 0;
	v3f centre;
	CachedVertexShaderSetting<float> m_lift{"litLift"};
	CachedVertexShaderSetting<float, 3> m_centre{"litCentreV"};

	void onSetUniforms(video::IMaterialRendererServices *s) override
	{
		m_lift.set(&lift, s);
		m_centre.set(centre, s);
	}
};

Shadows::Shadows(Opts opts) : m_opts(opts), m_uniforms(make_irr<Uniforms>())
{
	const u32 shader = m_opts.shaders->getShader("planet_shadow_shader", ShaderConstants{}, video::EMT_SOLID, m_uniforms.get());
	m_material.MaterialType = m_opts.shaders->getShaderInfo(shader).material;
	m_material.FogEnable = false;
	m_material.BackfaceCulling = false;
}

Shadows::~Shadows()
{
	if (m_target)
		m_opts.driver->removeRenderTarget(m_target);
	if (m_map)
		m_opts.driver->removeTexture(m_map);
	if (m_depth)
		m_opts.driver->removeTexture(m_depth);
}

Shadows::Map Shadows::draw(const Pass &pass)
{
	video::IVideoDriver *driver = m_opts.driver;
	if (!m_target) {
		m_map = driver->addRenderTargetTexture(core::dimension2du(SIDE, SIDE), "planet shadows", video::ECF_R32F);
		m_depth = driver->addRenderTargetTexture(core::dimension2du(SIDE, SIDE), "planet shadows depth", video::ECF_D32);
		m_target = driver->addRenderTarget();
		if (!m_map || !m_depth || !m_target)
			throw BaseException("planetarium: the driver made no shadow map");
		m_target->setTexture(m_map, m_depth);
	}
	// the map in the scene's frame (the body's, less the eye, × BS), its texels held to a lattice along the
	// ground so a shadow's edge doesn't crawl as the camera moves
	const Vec sun = unit(pass.sun);
	const double half = pass.reach * BS, deep = half * DEEP;
	const double texel = 2 * half / SIDE;
	const Vec a = unit(cross(sun, std::abs(sun.y) < 0.9 ? Vec{ 0, 1, 0 } : Vec{ 1, 0, 0 })), b = cross(sun, a);
	const Vec t{ pass.target.x * BS, pass.target.y * BS, pass.target.z * BS };
	const double ta = std::floor(dot(t, a) / texel) * texel, tb = std::floor(dot(t, b) / texel) * texel, ts = dot(t, sun);
	const Vec snapped{ a.x * ta + b.x * tb + sun.x * ts, a.y * ta + b.y * tb + sun.y * ts, a.z * ta + b.z * tb + sun.z * ts };
	const Vec middle{ snapped.x - pass.eye.x * BS, snapped.y - pass.eye.y * BS, snapped.z - pass.eye.z * BS };
	const core::matrix4 toShadows = fromSun(middle, sun, half, deep);

	video::IRenderTarget *was = driver->getCurrentRenderTarget();
	driver->setRenderTargetEx(m_target, video::ECBF_COLOR | video::ECBF_DEPTH, video::SColor(255, 255, 255, 255));
	driver->setTransform(video::ETS_VIEW, core::matrix4());
	driver->setTransform(video::ETS_PROJECTION, toShadows);
	m_uniforms->lift = pass.lift;
	m_uniforms->centre = v3f((f32)-pass.eye.x, (f32)-pass.eye.y, (f32)-pass.eye.z) * BS;
	for (const far::Tiles::Drawn &tile : pass.tiles) {
		core::matrix4 world;
		world.setTranslation(v3f((f32)(tile.middle.x - pass.eye.x), (f32)(tile.middle.y - pass.eye.y),
				(f32)(tile.middle.z - pass.eye.z)) * BS);
		driver->setTransform(video::ETS_WORLD, world);
		driver->setMaterial(m_material);
		for (const auto &part : tile.parts)
			driver->drawMeshBuffer(part.get());
	}
	driver->setRenderTargetEx(was, 0);
	// (depth is along the sun over ±deep: a texel's step of a slope at the sun's own angle is a texel deep)
	return { m_map, toShadows, (float)(BIAS * texel / deep) };
}

namespace {

Vec unit(const Vec &v)
{
	const double l = std::sqrt(dot(v, v));
	return { v.x / l, v.y / l, v.z / l };
}

Vec cross(const Vec &a, const Vec &b)
{
	return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

double dot(const Vec &a, const Vec &b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

core::matrix4 fromSun(const Vec &middle, const Vec &sun, double half, double deep)
{
	// Irrlicht's matrices are column-major: out_i = Σ_j in_j · M[j*4 + i], M[12..14] the translation
	const Vec a = unit(cross(sun, std::abs(sun.y) < 0.9 ? Vec{ 0, 1, 0 } : Vec{ 1, 0, 0 })), b = cross(sun, a);
	core::matrix4 m(core::matrix4::EM4CONST_NOTHING);
	float *p = m.pointer();
	const Vec rows[3] = { { a.x / half, a.y / half, a.z / half }, { b.x / half, b.y / half, b.z / half },
		{ -sun.x / deep, -sun.y / deep, -sun.z / deep } };
	for (int i = 0; i < 3; i++) {
		p[0 * 4 + i] = (f32)rows[i].x;
		p[1 * 4 + i] = (f32)rows[i].y;
		p[2 * 4 + i] = (f32)rows[i].z;
		p[12 + i] = (f32)-dot(rows[i], middle);
		p[i * 4 + 3] = 0;
	}
	p[15] = 1;
	return m;
}

} // namespace

} // namespace planetarium
