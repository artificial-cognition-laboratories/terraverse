// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/life/flora/bend/bend.h"
#include <algorithm>
#include <cmath>

namespace flora::bend {

namespace {

const float STEP = 1.f / 240;  // s: the springs' own step
const float FASTEST = 0.6f / STEP; // rad/s: a spring stiffer than this rings faster than it's stepped: it's held still
const float DAMPING = 0.5f;    // of critical: a stem sways home, a little past and back
const float MOST = 1.3f;       // radians a hinge turns at most
const float GIVE = 0.6f;       // of how far a push would turn it, how far it does in one step (it's sprung back as it's pushed)
const float STILL = 1e-2f;     // radians, and rad/s: at rest under this

F3 add(F3 a, F3 b) { return { a[0] + b[0], a[1] + b[1], a[2] + b[2] }; }
F3 sub(F3 a, F3 b) { return { a[0] - b[0], a[1] - b[1], a[2] - b[2] }; }
F3 mul(F3 a, float k) { return { a[0] * k, a[1] * k, a[2] * k }; }
float dot(F3 a, F3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
F3 cross(F3 a, F3 b) { return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] }; }
float length(F3 a) { return std::sqrt(dot(a, a)); }
F3 unit(F3 a, F3 otherwise = { 0, 1, 0 })
{
	const float l = length(a);
	return l > 1e-6f ? mul(a, 1 / l) : otherwise;
}
Pose rotation(F3 axis, float angle, F3 about);
Pose compose(const Pose &a, const Pose &b);
F3 closestOnSegment(F3 a, F3 b, F3 p);
std::pair<F3, F3> closestBetween(F3 a, F3 b, F3 c, F3 d);

} // namespace

F3 Pose::point(const F3 &p) const
{
	return { m[0][0] * p[0] + m[0][1] * p[1] + m[0][2] * p[2] + m[0][3], m[1][0] * p[0] + m[1][1] * p[1] + m[1][2] * p[2] + m[1][3],
		m[2][0] * p[0] + m[2][1] * p[1] + m[2][2] * p[2] + m[2][3] };
}

F3 Pose::way(const F3 &v) const
{
	return { m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2], m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2],
		m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2] };
}

Bend::Bend(const std::vector<bones::Bone> &bones) : m_bones(bones), m_hinges(bones.size()), m_poses(bones.size())
{
	m_low = { 1e9f, 1e9f, 1e9f };
	m_high = { -1e9f, -1e9f, -1e9f };
	for (size_t i = 0; i < bones.size(); i++) {
		const bones::Bone &b = bones[i];
		const F3 way = unit(sub(b.tip, b.pivot));
		Hinge &h = m_hinges[i];
		h.side = unit(cross(std::fabs(way[1]) < 0.9f ? F3{ 0, 1, 0 } : F3{ 1, 0, 0 }, way), { 1, 0, 0 });
		h.up = cross(way, h.side);
		// its spring's pace: stiffness over what it swings (all it carries, as if at its middle)
		const float inertia = std::max(b.mass * b.reach * b.reach / 3, 1e-6f);
		const float rate = std::sqrt(b.stiffness / inertia);
		h.rate = b.solid || rate > FASTEST ? 0 : rate;
		for (const F3 &p : { b.pivot, b.tip })
			for (int k = 0; k < 3; k++) {
				const float r = std::max(b.half, b.leaf_radius);
				m_low[k] = std::min(m_low[k], p[k] - r);
				m_high[k] = std::max(m_high[k], p[k] + r);
			}
		if (b.leaf_radius > 0)
			for (int k = 0; k < 3; k++) {
				m_low[k] = std::min(m_low[k], b.leaves[k] - b.leaf_radius);
				m_high[k] = std::max(m_high[k], b.leaves[k] + b.leaf_radius);
			}
	}
	pose();
}

bool Bend::near(const Body &body) const
{
	for (int k = 0; k < 3; k++) {
		const float lo = std::min(body.a[k], body.b[k]) - body.radius, hi = std::max(body.a[k], body.b[k]) + body.radius;
		// (bent, it reaches no further than its hinges turn it: within its box, give or take its tallest's sway)
		const float slack = (m_high[1] - m_low[1]) * 0.5f;
		if (hi < m_low[k] - slack || lo > m_high[k] + slack)
			return false;
	}
	return true;
}

void Bend::step(float dt, const std::vector<Body> &bodies)
{
	const int steps = std::clamp((int)std::ceil(dt / STEP), 1, 8);
	m_touched = false;
	for (int s = 0; s < steps; s++) {
		spring(dt / steps);
		pose();
		for (const Body &body : bodies)
			if (near(body) && push(body)) {
				m_touched = true;
				pose();
			}
	}
}

bool Bend::resting() const
{
	if (m_touched)
		return false;
	for (const Hinge &h : m_hinges)
		for (int k = 0; k < 2; k++)
			if (std::fabs(h.angle[k]) > STILL || std::fabs(h.speed[k]) > STILL)
				return false;
	return true;
}

// Each bone's pose: its parent's, then its own turn about its pivot.
void Bend::pose()
{
	for (size_t i = 0; i < m_bones.size(); i++) {
		const bones::Bone &b = m_bones[i];
		const Hinge &h = m_hinges[i];
		const F3 turn = add(mul(h.side, h.angle[0]), mul(h.up, h.angle[1]));
		const float angle = length(turn);
		const Pose own = rotation(unit(turn), angle, b.pivot);
		m_poses[i] = b.parent >= 0 ? compose(m_poses[b.parent], own) : own;
	}
}

// Turns each bone the body overlaps out of it: whether any was.
bool Bend::push(const Body &body)
{
	bool any = false;
	for (size_t i = 0; i < m_bones.size(); i++) {
		Hinge &h = m_hinges[i];
		if (h.rate == 0)
			continue;
		const bones::Bone &b = m_bones[i];
		const Pose &p = m_poses[i];
		const F3 pivot = p.point(b.pivot), tip = p.point(b.tip);
		// its stem, and the ball of its leaves: what overlaps the body most
		const auto [on_bone, on_body] = closestBetween(pivot, tip, body.a, body.b);
		F3 at = on_bone, from = on_body;
		float need = body.radius + b.half;
		if (b.leaf_radius > 0) {
			const F3 ball = p.point(b.leaves), on = closestOnSegment(body.a, body.b, ball);
			const float leaf_need = body.radius + b.leaf_radius * 0.6f;
			if (leaf_need - length(sub(ball, on)) > need - length(sub(on_bone, on_body))) {
				at = ball;
				from = on;
				need = leaf_need;
			}
		}
		const F3 apart = sub(at, from);
		const float distance = length(apart), depth = need - distance;
		if (depth <= 0)
			continue;
		const F3 lever = sub(at, pivot);
		const float arm = length(lever);
		if (arm < 1e-3f)
			continue;
		// the turn that moves `at` out along `apart`, as this bone's own (its parent's turn undone)
		const F3 out = unit(apart, unit(sub(at, add(body.a, mul(sub(body.b, body.a), 0.5f)))));
		const F3 axis = unit(cross(lever, out));
		const float angle = std::min(depth / arm, 0.5f) * GIVE;
		const F3 world = mul(axis, angle);
		F3 local = world;
		if (b.parent >= 0) {
			// (its parent's turn undone: a rotation's transpose)
			const Pose &q = m_poses[b.parent];
			local = { q.m[0][0] * world[0] + q.m[1][0] * world[1] + q.m[2][0] * world[2], q.m[0][1] * world[0] + q.m[1][1] * world[1] + q.m[2][1] * world[2],
				q.m[0][2] * world[0] + q.m[1][2] * world[1] + q.m[2][2] * world[2] };
		}
		for (int k = 0; k < 2; k++) {
			const float d = dot(local, k == 0 ? h.side : h.up);
			h.angle[k] = std::clamp(h.angle[k] + d, -MOST, MOST);
			h.speed[k] *= 0.5f; // (held where it's pushed, it loses its swing)
		}
		any = true;
	}
	return any;
}

// Each hinge sprung back toward rest, damped: semi-implicit, so a stiff one settles rather than ringing up.
void Bend::spring(float dt)
{
	for (Hinge &h : m_hinges) {
		if (h.rate == 0)
			continue;
		for (int k = 0; k < 2; k++) {
			h.speed[k] += (-h.rate * h.rate * h.angle[k] - 2 * DAMPING * h.rate * h.speed[k]) * dt;
			h.angle[k] = std::clamp(h.angle[k] + h.speed[k] * dt, -MOST, MOST);
		}
	}
}

namespace {

// A turn of `angle` about the unit `axis` through `about`.
Pose rotation(F3 axis, float angle, F3 about)
{
	const float c = std::cos(angle), s = std::sin(angle), t = 1 - c;
	const float x = axis[0], y = axis[1], z = axis[2];
	Pose p{};
	const float r[3][3] = { { t * x * x + c, t * x * y - s * z, t * x * z + s * y }, { t * x * y + s * z, t * y * y + c, t * y * z - s * x },
		{ t * x * z - s * y, t * y * z + s * x, t * z * z + c } };
	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 3; j++)
			p.m[i][j] = r[i][j];
		// (about `about`: it stays where it is)
		p.m[i][3] = about[i] - (r[i][0] * about[0] + r[i][1] * about[1] + r[i][2] * about[2]);
	}
	return p;
}

// `a` after `b`: b first, then a.
Pose compose(const Pose &a, const Pose &b)
{
	Pose out{};
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 4; j++) {
			float v = j == 3 ? a.m[i][3] : 0;
			for (int k = 0; k < 3; k++)
				v += a.m[i][k] * b.m[k][j];
			out.m[i][j] = v;
		}
	return out;
}

F3 closestOnSegment(F3 a, F3 b, F3 p)
{
	const F3 ab = sub(b, a);
	const float l = dot(ab, ab);
	const float t = l > 1e-9f ? std::clamp(dot(sub(p, a), ab) / l, 0.f, 1.f) : 0;
	return add(a, mul(ab, t));
}

// The nearest points of two segments (a–b, c–d): on the first, on the second.
std::pair<F3, F3> closestBetween(F3 a, F3 b, F3 c, F3 d)
{
	const F3 u = sub(b, a), v = sub(d, c), w = sub(a, c);
	const float uu = dot(u, u), uv = dot(u, v), vv = dot(v, v), uw = dot(u, w), vw = dot(v, w);
	const float den = uu * vv - uv * uv;
	float s = den > 1e-9f ? std::clamp((uv * vw - vv * uw) / den, 0.f, 1.f) : 0;
	float t = vv > 1e-9f ? std::clamp((uv * s + vw) / vv, 0.f, 1.f) : 0;
	s = uu > 1e-9f ? std::clamp((uv * t - uw) / uu, 0.f, 1.f) : 0;
	return { add(a, mul(u, s)), add(c, mul(v, t)) };
}

} // namespace

} // namespace flora::bend
