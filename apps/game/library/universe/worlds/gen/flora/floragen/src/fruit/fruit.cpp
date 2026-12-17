// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/fruit/fruit.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace flora::fruit {

namespace {

const float PI = 3.14159265f;
const float GOLDEN = 2.39996f;     // radians: the turn round a bunch's stalk from one fruit to the next
const float RIB_DEPTH = 0.22f;     // how deep a rib's groove is, of its radius
const float CURVE_MOST = 0.45f;    // a fully curved fruit's end out of line, of its length
const float PEAR_MOST = 1.3f;      // how far its widest moves along it (an exponent's, base 2)
const float BUNCH_LONG = 0.9f;     // a bunch's stalk, of a fruit's width, by the root of how many
const float BUNCH_WIDE = 1.1f;     // how far out of its stalk a bunch's fruit hang at its top, of a fruit's width
const float CAP_WIDE = 0.6f;       // a full cap's radius, of the fruit's width

struct P
{
	float x, y, z;
};
P operator+(P a, P b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
P operator*(P a, float k) { return { a.x * k, a.y * k, a.z * k }; }
float dot(P a, P b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
P cross(P a, P b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
P unit(P a);
float f(fix v) { return v / 65536.f; }

// A bunch as it's laid: its cells by where, each the part ranked highest laid there
class Laying
{
public:
	Laying(const Graph::Fruit &form, float across);
	std::vector<Cell> laid() const;

private:
	const Graph::Fruit &form;
	const float across;
	P down;    // the way it hangs: down, up, or out (+x) between
	P side;    // square to it, in its plane: the way a curve bends it
	P deep;    // square to both: the way a flat one's pressed
	std::map<std::array<int32_t, 3>, Cell> m_cells;
	std::vector<std::array<int32_t, 3>> m_order;

	void lay(P at, Part part, uint8_t blush);
	void rod(P from, P to, Part part);
	void body(P from);
	void cap(P from);
};

} // namespace

std::vector<Cell> cells(const Graph::Fruit &form, float across, int32_t grain)
{
	// (made bigger only till its longer way's the least: a pod a cell wide stays a pod)
	const float least = (form.bunch > 1 ? LEAST_BUNCHED : LEAST) * grain / 16.f, longest = across * std::max(1.f, f(form.length));
	return Laying(form, longest < least ? across * least / std::max(longest, 1e-3f) : across).laid();
}

namespace {

Laying::Laying(const Graph::Fruit &form, float across) : form(form), across(across)
{
	const float hang = std::clamp(f(form.hang), -1.f, 1.f);
	down = unit({ 1 - std::fabs(hang), hang, 0 });
	side = std::fabs(down.x) > 0.9f ? P{ 0, 1, 0 } : unit(cross(down, { 0, 0, 1 }));
	deep = cross(down, side);
	const int n = std::max(1, form.bunch);
	const float stalk = f(form.stalk) * across;
	// a bunch: its stalk out the way it hangs, each fruit round it by the golden turn, the first furthest out
	const float bunch = n > 1 ? BUNCH_LONG * across * std::sqrt((float)n) : 0;
	if (n > 1)
		rod({ 0, 0, 0 }, down * bunch, Part::Flesh);
	for (int i = 0; i < n; i++) {
		const float t = n > 1 ? (i + 0.5f) / n : 0, turn = GOLDEN * i;
		const P on = down * (bunch * t);
		const P out = n > 1 ? (side * std::cos(turn) + deep * std::sin(turn)) * (BUNCH_WIDE * across * (1.2f - 0.7f * t)) : P{ 0, 0, 0 };
		const P end = on + out + down * stalk;
		rod(on, end, Part::Flesh);
		cap(end);
		body(end);
	}
}

std::vector<Cell> Laying::laid() const
{
	std::vector<Cell> out;
	for (const auto &at : m_order)
		out.push_back(m_cells.at(at));
	return out;
}

// A cell at `at` (cells; a cell's middle at its whole numbers), keeping the higher ranked part
void Laying::lay(P at, Part part, uint8_t blush)
{
	const std::array<int32_t, 3> c{ (int32_t)std::lround(at.x), (int32_t)std::lround(at.y), (int32_t)std::lround(at.z) };
	const auto [had, fresh] = m_cells.try_emplace(c, Cell{ c, part, blush });
	if (fresh)
		m_order.push_back(c);
	else if (info(part).rank > info(had->second.part).rank)
		had->second = { c, part, blush };
}

// A stalk a cell thick
void Laying::rod(P from, P to, Part part)
{
	const P d = to + from * -1;
	const int steps = std::max(1, (int)std::ceil(std::sqrt(dot(d, d)) * 2));
	for (int k = 0; k <= steps; k++)
		lay(from + d * ((float)k / steps), part, 0);
}

/*
	The body from its stalk end: each cell near it kept if its middle's inside. How far along it a cell is is how far
	it is the way it hangs (a curve bends it square to that, toward `side`); there its radius is the profile's (a
	sphere's, its widest moved by FruitPear), pressed toward `deep` by FruitFlat and grooved by its ribs. Blushed by
	how far along it is, its last FruitBlush deepest.
*/
void Laying::body(P from)
{
	const float length = std::max(1.f, across * std::max(0.3f, f(form.length)));
	const float bend = std::clamp(f(form.curve), 0.f, 1.f) * CURVE_MOST * length;
	const float squeeze = 1 - std::clamp(f(form.flat), 0.f, 0.95f);
	const float warp = std::exp2(std::clamp(f(form.pear), -1.f, 1.f) * PEAR_MOST), blush = std::clamp(f(form.blush), 0.f, 1.f);
	const int reach = (int)std::ceil(length + across + bend) + 1;
	const std::array<int32_t, 3> mid{ (int32_t)std::lround(from.x), (int32_t)std::lround(from.y), (int32_t)std::lround(from.z) };
	for (int32_t x = mid[0] - reach; x <= mid[0] + reach; x++)
		for (int32_t y = mid[1] - reach; y <= mid[1] + reach; y++)
			for (int32_t z = mid[2] - reach; z <= mid[2] + reach; z++) {
				const P c{ (float)x, (float)y, (float)z };
				const float a = dot(c + from * -1, down) / length;
				if (a < 0 || a > 1)
					continue;
				const float w = std::pow(a, warp);
				const float r = across / 2 * std::sqrt(std::max(0.f, 4 * w * (1 - w)));
				const P d = c + (from + down * (length * a) + side * (bend * a * a)) * -1;
				const float u = dot(d, side), v = dot(d, deep) / squeeze;
				const float ribbed = form.ribs > 0 ? r * (1 - RIB_DEPTH * (1 - std::cos(form.ribs * std::atan2(v, u))) / 2) : r;
				if (std::sqrt(u * u + v * v) > std::max(ribbed, 0.5f))
					continue;
				const float deepest = blush > 0 ? std::clamp((a - (1 - blush)) / blush, 0.f, 1.f) : 0;
				lay(c, Part::Fruit, (uint8_t)std::min(BLUSHES - 1, (int)(deepest * BLUSHES)));
			}
}

// Its cap: a ring of sepals round where it meets its stalk, a cell under it
void Laying::cap(P from)
{
	const float r = std::clamp(f(form.cap), 0.f, 1.f) * CAP_WIDE * across;
	if (r < 0.75f)
		return;
	const int n = std::max(5, (int)std::ceil(2 * PI * r));
	for (int k = 0; k < n; k++) {
		const float turn = 2 * PI * k / n;
		for (float out = 0.5f; out <= r; out += 0.5f)
			lay(from + down * 0.5f + (side * std::cos(turn) + deep * std::sin(turn)) * out, Part::Leaf, 0);
	}
}

P unit(P a)
{
	const float len = std::sqrt(dot(a, a));
	return len > 1e-6f ? a * (1 / len) : P{ 0, -1, 0 };
}

} // namespace

} // namespace flora::fruit
