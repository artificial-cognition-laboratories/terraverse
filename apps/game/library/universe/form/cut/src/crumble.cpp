// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/form/cut/src/crumble.h"
#include <deque>
#include <unordered_map>
#include <unordered_set>

namespace crumble {

namespace {

using Key = uint64_t;
static_assert(shape::STEPS == 16, "a node's sixteenths: nodeOf shifts by 4");
const v3s32 UP(0, 1, 0);
const v3s32 SIDES[] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };

Key key(v3s32 c);
v3s16 nodeOf(v3s32 c);

// The ground as the rules read it: the view, each node asked once, less what's fallen so far.
class Ground
{
public:
	explicit Ground(const View &view) : m_view(view) {}

	Kind node(v3s16 n);
	// A sixteenth's kind: its node's, if it's filled and hasn't fallen; else EMPTY.
	Kind at(v3s32 c);
	void fall(v3s32 c) { m_gone.insert(key(c)); m_fallen.push_back(c); }
	const std::vector<v3s32> &fallen() const { return m_fallen; }

private:
	const View &m_view;
	std::unordered_map<v3s16, Kind> m_nodes;
	std::unordered_set<Key> m_gone;
	std::vector<v3s32> m_fallen;
};

void hanging(Ground &ground, const peel::Box &box);
void unheld(Ground &ground, const peel::Box &box);

} // namespace

std::vector<v3s32> falls(const View &view, const peel::Box &box)
{
	Ground ground(view);
	hanging(ground, box);
	unheld(ground, box);
	return ground.fallen();
}

namespace {

Kind Ground::node(v3s16 n)
{
	const auto [it, fresh] = m_nodes.try_emplace(n, Kind::EMPTY);
	if (fresh)
		it->second = m_view.node(n);
	return it->second;
}

Kind Ground::at(v3s32 c)
{
	const v3s16 n = nodeOf(c);
	const Kind k = node(n);
	if (k == Kind::EMPTY || k == Kind::FIXED)
		return k;
	const v3s16 cell(c.X & (shape::STEPS - 1), c.Y & (shape::STEPS - 1), c.Z & (shape::STEPS - 1));
	return m_view.filled(n, cell) && !m_gone.count(key(c)) ? k : Kind::EMPTY;
}

// Loose matter can't hang: in each loose node round the hole, lowest first, each run of loose cells up from nothing
// falls if nothing's on it.
void hanging(Ground &ground, const peel::Box &box)
{
	const v3s16 lo = nodeOf(box.min) - v3s16(1, 1, 1), hi = nodeOf(box.max) + v3s16(1, 1, 1);
	for (s16 ny = lo.Y; ny <= hi.Y; ny++)
		for (s16 nz = lo.Z; nz <= hi.Z; nz++)
			for (s16 nx = lo.X; nx <= hi.X; nx++) {
				if (ground.node({ nx, ny, nz }) != Kind::LOOSE)
					continue;
				const v3s32 base = v3s32(nx, ny, nz) * shape::STEPS;
				for (s32 z = 0; z < shape::STEPS; z++)
					for (s32 x = 0; x < shape::STEPS; x++)
						for (s32 y = 0; y < shape::STEPS; y++) {
							const v3s32 c = base + v3s32(x, y, z);
							if (ground.at(c) != Kind::LOOSE || ground.at(c - UP) != Kind::EMPTY)
								continue;
							v3s32 top = c;
							size_t tall = 1;
							while (tall <= HANG && ground.at(top + UP) == Kind::LOOSE) {
								top += UP;
								tall++;
							}
							if (tall > HANG || ground.at(top + UP) != Kind::EMPTY)
								continue; // too tall, or something rests on it: it holds
							for (v3s32 d = c; d.Y <= top.Y; d += UP)
								ground.fall(d);
						}
			}
}

// A piece held by nothing falls: from every cell touching the hole, and every cell touching what fell, cut ground is
// followed until it reaches something fixed or more than a metre of itself; a piece that ran out first falls.
void unheld(Ground &ground, const peel::Box &box)
{
	std::vector<v3s32> seeds = ground.fallen();
	const size_t fell = seeds.size();
	for (size_t i = 0; i < fell; i++)
		for (const v3s32 &d : SIDES)
			seeds.push_back(seeds[i] + d);
	for (s32 a = box.min.Y; a <= box.max.Y; a++)
		for (s32 b = box.min.Z; b <= box.max.Z; b++)
			seeds.insert(seeds.end(), { { box.min.X - 1, a, b }, { box.max.X + 1, a, b } });
	for (s32 a = box.min.X; a <= box.max.X; a++)
		for (s32 b = box.min.Z; b <= box.max.Z; b++)
			seeds.insert(seeds.end(), { { a, box.min.Y - 1, b }, { a, box.max.Y + 1, b } });
	for (s32 a = box.min.X; a <= box.max.X; a++)
		for (s32 b = box.min.Y; b <= box.max.Y; b++)
			seeds.insert(seeds.end(), { { a, b, box.min.Z - 1 }, { a, b, box.max.Z + 1 } });

	std::unordered_set<Key> held;
	for (size_t i = fell; i < seeds.size(); i++) {
		const v3s32 seed = seeds[i];
		const Kind k = ground.at(seed);
		if ((k != Kind::LOOSE && k != Kind::CUT) || held.count(key(seed)))
			continue;
		std::unordered_set<Key> seen{ key(seed) };
		std::vector<v3s32> piece{ seed };
		std::deque<v3s32> next{ seed };
		bool anchored = false;
		while (!next.empty() && !anchored) {
			const v3s32 c = next.front();
			next.pop_front();
			for (const v3s32 &d : SIDES) {
				const v3s32 n = c + d;
				const Kind kn = ground.at(n);
				if (kn == Kind::EMPTY || seen.count(key(n)))
					continue;
				if (kn == Kind::FIXED || held.count(key(n)) || piece.size() >= HELD) {
					anchored = true;
					break;
				}
				seen.insert(key(n));
				piece.push_back(n);
				next.push_back(n);
			}
		}
		if (anchored)
			held.insert(seen.begin(), seen.end());
		else
			for (const v3s32 &c : piece)
				ground.fall(c);
	}
}

Key key(v3s32 c)
{
	constexpr s32 MID = 1 << 20;
	return (Key(uint32_t(c.X + MID)) << 42) | (Key(uint32_t(c.Y + MID)) << 21) | Key(uint32_t(c.Z + MID));
}

v3s16 nodeOf(v3s32 c)
{
	return v3s16(c.X >> 4, c.Y >> 4, c.Z >> 4);
}

} // namespace

} // namespace crumble
