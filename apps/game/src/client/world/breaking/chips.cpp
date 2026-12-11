// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/breaking/chips.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace breaking {

namespace {
constexpr int S = shape::STEPS;
constexpr size_t MOST_SINGLE = 300; // cells a hit throws one by one: past this, eight to a chip
constexpr float BOUNCE = 0.3f;      // of its speed into what it hit, kept going back out
constexpr float SKID = 0.6f;        // of its speed along the ground, kept at a bounce
constexpr float DRAG = 0.4f;        // /s: the air (a chip's a light thing)
constexpr float RESTS = 0.35f;      // nodes/s: slower than this on the ground and it lies
constexpr float FADE = 0.6f;        // s it takes to shrink away
constexpr float LONGEST = 15;       // s one lasts, whatever it's doing
constexpr float STEP = 0.8f / S;    // nodes: the furthest one moves before it looks again

v3s32 cellAt(v3f p);
v3f centreOf(v3s16 node, v3s16 in);
} // namespace

Chips::Chips(Opts o) : o(std::move(o)), m_random(this->o.seed) {}

void Chips::add(const Hit &hit)
{
	size_t total = 0;
	for (const Taken &t : hit.taken)
		total += t.cells.count();
	const bool merged = total > MOST_SINGLE;
	for (const Taken &t : hit.taken) {
		// eight cells to a chip, when there are many: as many of the eight as there are, its size by their share
		std::map<std::tuple<s16, s16, s16>, std::pair<int, v3s16>> groups;
		for (s16 y = 0; y < S; y++)
			for (s16 z = 0; z < S; z++)
				for (s16 x = 0; x < S; x++) {
					const v3s16 in(x, y, z);
					if (!t.cells.has(in))
						continue;
					if (!merged) {
						throwOne(hit, centreOf(t.node, in), 1.f / S, o.colour(t.content, t.param2, in));
						continue;
					}
					auto &g = groups[{ s16(x / 2), s16(y / 2), s16(z / 2) }];
					if (g.first++ == 0)
						g.second = in;
				}
		for (const auto &[at, g] : groups) {
			const v3s16 corner(std::get<0>(at) * 2, std::get<1>(at) * 2, std::get<2>(at) * 2);
			throwOne(hit, centreOf(t.node, corner) + v3f(0.5f / S), 2.f / S * std::cbrt(g.first / 8.f),
					o.colour(t.content, t.param2, g.second));
		}
	}
	if (m_chips.size() > o.most)
		m_chips.erase(m_chips.begin(), m_chips.begin() + (m_chips.size() - o.most));
}

void Chips::throwOne(const Hit &hit, v3f at, float size, video::SColor colour)
{
	std::uniform_real_distribution<float> unit(-1, 1), share(0, 1);
	const v3f from = at - hit.from;
	const float off = from.getLength();
	const v3f out = off > 1e-3f ? from / off : -hit.dir;
	// out of the face, against the stroke, away from where it struck, up a little, and no two alike
	v3f way = -hit.dir + out * 0.8f + v3f(0, 0.6f, 0) + v3f(unit(m_random), unit(m_random), unit(m_random)) * 0.5f;
	way.normalize();
	const float speed = hit.speed * (0.35f + 0.65f * share(m_random)) / (1 + off * 2);
	Chip c;
	c.at = at;
	c.velocity = way * speed;
	c.axis = v3f(unit(m_random), unit(m_random), unit(m_random));
	if (c.axis.getLengthSQ() < 1e-4f)
		c.axis = v3f(0, 1, 0);
	c.axis.normalize();
	c.spin = (200 + 700 * share(m_random)) * (hit.speed > 0 ? speed / hit.speed : 0);
	c.size = size;
	c.colour = colour;
	c.lies = 2 + 2.5f * share(m_random);
	m_chips.push_back(c);
}

void Chips::step(float dt)
{
	for (Chip &c : m_chips) {
		c.age += dt;
		if (c.lying > 0)
			c.lying += dt;
		else
			fly(c, dt);
	}
	m_chips.erase(std::remove_if(m_chips.begin(), m_chips.end(),
						  [](const Chip &c) { return c.lying > c.lies + FADE || c.age > LONGEST; }),
			m_chips.end());
}

float Chips::shown(const Chip &c)
{
	return c.lying > c.lies ? std::max(0.f, 1 - (c.lying - c.lies) / FADE) : 1;
}

void Chips::fly(Chip &c, float dt)
{
	const int steps = std::clamp((int)std::ceil(c.velocity.getLength() * dt / STEP), 1, 16);
	const float h = dt / steps;
	bool grounded = false;
	for (int i = 0; i < steps; i++) {
		c.velocity.Y -= GRAVITY * h;
		c.velocity *= 1 - DRAG * h;
		// (one that starts in what's solid, the map not yet told it's gone, flies out of it freely)
		const bool free = !o.solid(cellAt(c.at));
		for (int axis = 0; axis < 3; axis++) {
			v3f next = c.at;
			(&next.X)[axis] += (&c.velocity.X)[axis] * h;
			if (!free || !o.solid(cellAt(next))) {
				c.at = next;
				continue;
			}
			float &along = (&c.velocity.X)[axis];
			grounded = grounded || (axis == 1 && along < 0);
			along *= -BOUNCE;
			for (int other = 0; other < 3; other++)
				if (other != axis)
					(&c.velocity.X)[other] *= SKID;
			c.spin *= SKID;
		}
	}
	c.turn += c.spin * dt;
	if (grounded && c.velocity.getLength() < RESTS) {
		c.velocity = v3f(0);
		c.spin = 0;
		c.lying = 1e-4f;
	}
}

namespace {

v3s32 cellAt(v3f p)
{
	return v3s32((s32)std::floor((p.X + 0.5f) * S), (s32)std::floor((p.Y + 0.5f) * S), (s32)std::floor((p.Z + 0.5f) * S));
}

v3f centreOf(v3s16 node, v3s16 in)
{
	return v3f(node.X, node.Y, node.Z) + (v3f(in.X, in.Y, in.Z) + v3f(0.5f)) / (float)S - v3f(0.5f);
}

} // namespace

} // namespace breaking
