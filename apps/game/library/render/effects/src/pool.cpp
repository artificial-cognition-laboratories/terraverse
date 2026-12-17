// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/effects/src/pool.h"
#include <algorithm>
#include <cassert>
#include <cmath>

namespace effects {

namespace {

constexpr float REST = 0.25f;     // m/s: a settling voxel this slow on a block stops
constexpr float SCRAPE = 0.6f;    // the share of its speed along a block a voxel keeps when it hits it
constexpr float CHURN_TURN = 0.4f; // how fast the churn's field turns, a second

// The churn's field at p: the curl of a field of sines, so it swirls and never gathers voxels into a place
v3f churn(v3f p, float size, float clock);
// p turned by `angle` round the line through `about` along `axis` (a unit)
v3f turned(v3f p, v3f about, v3f axis, float angle);
size_t sampleOf(float t);

} // namespace

Pool::Pool(Opts opts) : m_opts(opts)
{}

bool Pool::add(const Spawn &s)
{
	if (m_x.size() >= m_opts.most) {
		m_dropped++;
		return false;
	}
	m_x.push_back(s.at.X);
	m_y.push_back(s.at.Y);
	m_z.push_back(s.at.Z);
	m_vx.push_back(s.velocity.X);
	m_vy.push_back(s.velocity.Y);
	m_vz.push_back(s.velocity.Z);
	m_age.push_back(s.age);
	m_life.push_back(s.life);
	m_size.push_back(s.size);
	m_owner.push_back(s.owner);
	m_emitter.push_back(s.emitter);
	m_rest.push_back(0);
	return true;
}

void Pool::step(float dt, std::vector<Owner> &owners, const Solid &solid)
{
	m_clock += dt;
	m_glow.clear();
	m_solid.clear();
	for (size_t i = 0; i < m_x.size();) {
		Owner &o = owners[m_owner[i]];
		m_age[i] += dt;
		if (m_age[i] >= m_life[i]) {
			assert(o.live > 0);
			o.live--;
			remove(i);
			continue;
		}
		const EmitterDef &e = o.def->def.emitters[m_emitter[i]];
		const Forces &f = e.forces;
		const v3f from(m_x[i], m_y[i], m_z[i]);
		if (!m_rest[i]) {
			v3f v(m_vx[i], m_vy[i], m_vz[i]);
			v.Y -= f.gravity * dt;
			if (f.churn != 0)
				v += churn(from, f.churn_size, m_clock) * (f.churn * dt);
			if (f.pull != 0) {
				const v3f to = o.at - from;
				const float d = to.getLength();
				if (d > 1e-3f)
					v += to * (f.pull * dt / d);
			}
			v *= std::max(0.f, 1 - f.drag * dt);
			v3f p = from + v * dt;
			if (f.swirl != 0)
				p = turned(p, o.at, o.dir, f.swirl * dt);
			m_x[i] = p.X;
			m_y[i] = p.Y;
			m_z[i] = p.Z;
			m_vx[i] = v.X;
			m_vy[i] = v.Y;
			m_vz[i] = v.Z;
			if (e.collide != Collide::None && solid)
				collide(i, from, e, solid);
		}

		const BakedEmitter &b = o.def->emitters[m_emitter[i]];
		const size_t at = sampleOf(m_age[i] / m_life[i]);
		const Voxel v{ .at = { m_x[i], m_y[i], m_z[i] }, .size = m_size[i] * b.grow[at], .rgb = b.colour[at],
			.emission = b.emission[at] };
		if (v.size > 0)
			(e.blend == Blend::Glow ? m_glow : m_solid).push_back(v);
		i++;
	}
}

void Pool::clear(std::vector<Owner> &owners)
{
	for (const uint32_t o : m_owner)
		owners[o].live--;
	for (auto *v : { &m_x, &m_y, &m_z, &m_vx, &m_vy, &m_vz, &m_age, &m_life, &m_size })
		v->clear();
	m_owner.clear();
	m_emitter.clear();
	m_rest.clear();
	m_glow.clear();
	m_solid.clear();
}

void Pool::remove(size_t i)
{
	const auto take = [i](auto &v) {
		v[i] = v.back();
		v.pop_back();
	};
	for (auto *v : { &m_x, &m_y, &m_z, &m_vx, &m_vy, &m_vz, &m_age, &m_life, &m_size })
		take(*v);
	take(m_owner);
	take(m_emitter);
	take(m_rest);
}

void Pool::collide(size_t i, v3f from, const EmitterDef &e, const Solid &solid)
{
	const auto cell = [](float c) { return (int)std::floor(c); };
	const int nx = cell(m_x[i]), ny = cell(m_y[i]), nz = cell(m_z[i]);
	if (!solid(nx, ny, nz))
		return;
	const float keep = e.collide == Collide::Settle ? 0 : e.bounce;
	// back out along each axis it crossed into the block; a voxel already inside one (thrown there) is let be
	const int ox = cell(from.X), oy = cell(from.Y), oz = cell(from.Z);
	bool hit = false;
	if (oy != ny && !solid(nx, oy, nz)) {
		m_y[i] = from.Y;
		m_vy[i] = -m_vy[i] * keep;
		hit = true;
	}
	if (ox != nx && solid(nx, cell(m_y[i]), nz) && !solid(ox, cell(m_y[i]), nz)) {
		m_x[i] = from.X;
		m_vx[i] = -m_vx[i] * keep;
		hit = true;
	}
	if (oz != nz && solid(cell(m_x[i]), cell(m_y[i]), nz) && !solid(cell(m_x[i]), cell(m_y[i]), oz)) {
		m_z[i] = from.Z;
		m_vz[i] = -m_vz[i] * keep;
		hit = true;
	}
	if (!hit) { // into a corner, or across an edge: back where it was, every way it came turned
		m_x[i] = from.X;
		m_y[i] = from.Y;
		m_z[i] = from.Z;
		m_vx[i] = -m_vx[i] * keep;
		m_vy[i] = -m_vy[i] * keep;
		m_vz[i] = -m_vz[i] * keep;
	}
	m_vx[i] *= SCRAPE;
	m_vz[i] *= SCRAPE;
	if (e.collide == Collide::Settle) {
		const float speed = std::sqrt(m_vx[i] * m_vx[i] + m_vy[i] * m_vy[i] + m_vz[i] * m_vz[i]);
		if (speed < REST && solid(cell(m_x[i]), cell(m_y[i]) - 1, cell(m_z[i]))) {
			m_vx[i] = m_vy[i] = m_vz[i] = 0;
			m_rest[i] = 1;
		}
	}
}

namespace {

v3f churn(v3f p, float size, float clock)
{
	const float k = 1 / size;
	const float a = clock * CHURN_TURN, b = a * 1.3f + 1.7f, c = a * 0.7f + 4.1f;
	const float x = p.X * k, y = p.Y * k, z = p.Z * k;
	// the field (sin(y+a) cos z, sin(z+b) cos x, sin(x+c) cos y); its curl, each part's derivative by hand
	const float dAz_dy = -std::sin(x + c) * std::sin(y), dAy_dz = std::cos(z + b) * std::cos(x);
	const float dAx_dz = -std::sin(y + a) * std::sin(z), dAz_dx = std::cos(x + c) * std::cos(y);
	const float dAy_dx = -std::sin(z + b) * std::sin(x), dAx_dy = std::cos(y + a) * std::cos(z);
	return { dAz_dy - dAy_dz, dAx_dz - dAz_dx, dAy_dx - dAx_dy };
}

v3f turned(v3f p, v3f about, v3f axis, float angle)
{
	// Rodrigues: r cos θ + (k × r) sin θ + k (k · r)(1 − cos θ)
	const v3f r = p - about;
	const float c = std::cos(angle), s = std::sin(angle);
	return about + r * c + axis.crossProduct(r) * s + axis * (axis.dotProduct(r) * (1 - c));
}

size_t sampleOf(float t)
{
	return std::min(SAMPLES - 1, (size_t)(std::clamp(t, 0.f, 1.f) * (SAMPLES - 1) + 0.5f));
}

} // namespace

} // namespace effects
