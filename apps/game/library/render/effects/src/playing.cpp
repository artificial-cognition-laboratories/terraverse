// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/effects/src/playing.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace effects {

namespace {

constexpr float TAU = 2 * std::numbers::pi_v<float>;

// Where a voxel starts about the effect's place, and which way is out, by its emitter's shape (the effect turned
// to point `dir`)
struct Start
{
	v3f offset, out;
};
Start start(const EmitterDef &e, const Owner &o, float sweep, Rng &rng);
// A new jagged path for a bolt of `length` along `dir`, wandering `jag` from straight, with a few forks
void lightning(Owner &o, const EmitterDef &e, float length);
// Two units square to `dir` and each other
struct Across
{
	v3f u, w;
};
Across across(v3f dir);
v3f anyWay(Rng &rng);

} // namespace

Id Playing::play(const Play &p)
{
	auto free = std::find_if(m_owners.begin(), m_owners.end(), [](const Owner &o) { return !o.used; });
	if (free == m_owners.end()) {
		m_owners.emplace_back();
		free = m_owners.end() - 1;
	}
	Owner &o = *free;
	const uint32_t gen = o.gen + 1;
	o = Owner{};
	o.def = p.def;
	o.at = p.at;
	o.moved_to = p.at;
	o.dir = p.dir.getLength() > 1e-6f ? v3f(p.dir).normalize() : v3f(0, 1, 0);
	o.gen = gen;
	o.used = true;
	o.emitting = true;
	o.rng.state = p.seed;
	o.owed.assign(p.def->def.emitters.size(), 0);
	o.burst.assign(p.def->def.emitters.size(), false);
	o.length = p.length;
	return { (uint32_t)(free - m_owners.begin()), gen };
}

void Playing::move(Id id, v3f at, v3f dir)
{
	if (Owner *o = find(id)) {
		o->moved_to = at;
		o->moved = true;
		if (dir.getLength() > 1e-6f)
			o->dir = v3f(dir).normalize();
	}
}

void Playing::stop(Id id)
{
	if (Owner *o = find(id))
		o->emitting = false;
}

void Playing::emit(float dt, Pool &pool)
{
	for (uint32_t slot = 0; slot < m_owners.size(); slot++) {
		Owner &o = m_owners[slot];
		if (!o.used)
			continue;
		const v3f was = o.at;
		o.motion = dt > 0 && o.moved ? (o.moved_to - was) / dt : v3f(0, 0, 0);
		o.moved = false;
		if (o.emitting)
			emitOne(slot, dt, pool);
		else
			o.stopped += dt;
		o.at = o.moved_to;
	}
}

void Playing::sweep()
{
	for (Owner &o : m_owners)
		if (o.used && !o.emitting && o.live == 0) {
			o.used = false;
			o.def.reset();
		}
}

void Playing::clear()
{
	for (Owner &o : m_owners) {
		o.used = false;
		o.emitting = false;
		o.def.reset();
	}
}

uint32_t Playing::emitting() const
{
	return (uint32_t)std::count_if(m_owners.begin(), m_owners.end(), [](const Owner &o) { return o.used && o.emitting; });
}

Owner *Playing::find(Id id)
{
	if (id.gen == 0 || id.slot >= m_owners.size())
		return nullptr;
	Owner &o = m_owners[id.slot];
	return o.used && o.gen == id.gen ? &o : nullptr;
}

// Its emitters' voxels over the step from `age` to `age + dt`: a rate's spread across the step, along the way the
// effect moved, each aged by how far into the step it came, so a fast trail is a line and not beads
void Playing::emitOne(uint32_t slot, float dt, Pool &pool)
{
	Owner &o = m_owners[slot];
	const EffectDef &def = o.def->def;
	const float from = o.age, to = o.age + dt;
	for (size_t i = 0; i < def.emitters.size(); i++) {
		const EmitterDef &e = def.emitters[i];
		const float until = e.until < 0 ? def.life : std::min(e.until, def.life);
		if (e.shape == Shape::Bolt && (o.path.empty() || o.path_age >= e.flicker)) {
			lightning(o, e, o.length > 0 ? o.length : e.length);
			o.path_age = 0;
		}
		// (how far through its emitting it is: a sweep's radius)
		const float sweep = until > e.from ? std::clamp((from - e.from) / (until - e.from), 0.f, 1.f) : 0.f;
		const float on = std::max(from, e.from), off = std::min(to, until);
		uint32_t n = 0;
		if (!o.burst[i] && to > e.from && from <= e.from) {
			n += e.burst;
			o.burst[i] = true;
		}
		if (off > on) {
			o.owed[i] += e.rate * (off - on);
			const float whole = std::floor(o.owed[i] + 1e-3f); // (a float sum short of a whole by its rounding)
			n += (uint32_t)whole;
			o.owed[i] -= whole;
		}
		for (uint32_t k = 0; k < n; k++) {
			const float late = 1 - (k + 0.5f) / n; // the share of the step left after it's thrown
			const Start s = start(e, o, sweep, o.rng);
			const float speed = o.rng.between(e.speed.least, e.speed.most);
			const v3f velocity = s.out * speed + o.dir * e.along + o.motion * e.inherit;
			const v3f at = o.at + (o.moved_to - o.at) * (1 - late) + s.offset;
			Spawn spawn{ .at = at, .velocity = velocity, .life = o.rng.between(e.life.least, e.life.most),
				.size = o.rng.between(e.size.least, e.size.most), .age = late * dt, .owner = slot,
				.emitter = (uint8_t)i };
			if (pool.add(spawn))
				o.live++;
		}
	}
	o.age = to;
	o.path_age += dt;
	if (o.age >= def.life) {
		if (def.loop) {
			o.age -= def.life;
			std::fill(o.burst.begin(), o.burst.end(), false);
		} else {
			o.emitting = false;
		}
	}
}

namespace {

Start start(const EmitterDef &e, const Owner &o, float sweep, Rng &rng)
{
	const v3f dir = o.dir;
	const auto [u, w] = across(dir);
	const float radius = e.radius_to < 0 ? e.radius : e.radius + (e.radius_to - e.radius) * sweep;
	switch (e.shape) {
	case Shape::Point:
		return { { 0, 0, 0 }, anyWay(rng) };
	case Shape::Sphere: {
		const v3f out = anyWay(rng);
		return { out * (radius * std::cbrt(rng.unit())), out };
	}
	case Shape::Shell: {
		const v3f out = anyWay(rng);
		return { out * radius, out };
	}
	case Shape::Ring:
	case Shape::Disc: {
		const float a = rng.unit() * TAU;
		const v3f out = u * std::cos(a) + w * std::sin(a);
		const float r = e.shape == Shape::Ring ? radius : radius * std::sqrt(rng.unit());
		return { out * r, out };
	}
	case Shape::Cone: {
		// even over the cap of the sphere within `angle` of the way
		const float z = 1 - rng.unit() * (1 - std::cos(e.angle)), r = std::sqrt(std::max(0.f, 1 - z * z));
		const float a = rng.unit() * TAU;
		return { { 0, 0, 0 }, dir * z + (u * std::cos(a) + w * std::sin(a)) * r };
	}
	case Shape::Line: {
		const float a = rng.unit() * TAU;
		return { dir * ((o.length > 0 ? o.length : e.length) * rng.unit()), u * std::cos(a) + w * std::sin(a) };
	}
	case Shape::Bolt: {
		// a point along the path, as likely anywhere on it as anywhere else
		float along = rng.unit() * o.path_len;
		for (const Owner::Segment &s : o.path) {
			const float l = (s.b - s.a).getLength();
			if (along <= l || &s == &o.path.back()) {
				const float a = rng.unit() * TAU;
				return { s.a + (s.b - s.a) * (l > 0 ? std::min(along / l, 1.f) : 0.f), u * std::cos(a) + w * std::sin(a) };
			}
			along -= l;
		}
		return { { 0, 0, 0 }, anyWay(rng) };
	}
	}
	return { { 0, 0, 0 }, dir };
}

void lightning(Owner &o, const EmitterDef &e, float length)
{
	constexpr float STEP = 0.4f; // m between its kinks
	constexpr int FORKS = 3;
	const auto [u, w] = across(o.dir);
	o.path.clear();
	// a walk from `from` along `way` for `len`, each kink thrown sideways, pulled back to the line toward its end
	const auto walk = [&](v3f from, v3f way, float len, float jag) {
		const int n = std::max(2, (int)std::ceil(len / STEP));
		v3f at = from;
		for (int k = 1; k <= n; k++) {
			const float t = (float)k / n;
			const float pinch = k == n ? 0.f : std::sin(t * std::numbers::pi_v<float>);
			const float a = o.rng.unit() * TAU;
			const v3f next = from + way * (len * t) + (u * std::cos(a) + w * std::sin(a)) * (jag * pinch * o.rng.unit());
			o.path.push_back({ at, next });
			at = next;
		}
	};
	walk({ 0, 0, 0 }, o.dir, length, e.radius);
	const size_t main = o.path.size();
	for (int f = 0; f < FORKS && main > 2; f++) {
		const v3f root = o.path[1 + (size_t)(o.rng.unit() * (main - 2))].b;
		const float a = o.rng.unit() * TAU;
		const v3f way = (o.dir + (u * std::cos(a) + w * std::sin(a)) * 0.8f).normalize();
		walk(root, way, length * o.rng.between(0.15f, 0.35f), e.radius * 0.6f);
	}
	o.path_len = 0;
	for (const Owner::Segment &s : o.path)
		o.path_len += (s.b - s.a).getLength();
}

Across across(v3f dir)
{
	const v3f other = std::abs(dir.Y) < 0.9f ? v3f(0, 1, 0) : v3f(1, 0, 0);
	const v3f u = dir.crossProduct(other).normalize();
	return { u, dir.crossProduct(u) };
}

v3f anyWay(Rng &rng)
{
	const float z = rng.unit() * 2 - 1, r = std::sqrt(std::max(0.f, 1 - z * z)), a = rng.unit() * TAU;
	return { r * std::cos(a), z, r * std::sin(a) };
}

} // namespace

} // namespace effects
