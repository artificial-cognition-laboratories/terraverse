// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/land/survey.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace far {
namespace survey {

namespace {

constexpr s32 N = TILE + 2; // cells a side, its rim's included: index k is cell k − 1
// the lines decided first: either side of each edge, and between them every STEP
constexpr std::array<s32, 7> LINES{ 0, 1, 1 + STEP, 1 + 2 * STEP, 1 + 3 * STEP, N - 2, N - 1 };
static_assert(1 + 4 * STEP == N - 1);

// One tile's survey under way: what each cell is, and the reads and fills that decide it
class Surveyor
{
public:
	explicit Surveyor(const Ask &ask);
	Read take();

private:
	enum class State : u8 { Open, Read, Filled, None };
	size_t at(s32 ki, s32 kj) const { return (size_t)kj * N + ki; }
	void read(size_t k);
	bool wet(size_t k) const; // (decided)
	// a line's cells from position lo to hi (both decided): read finer where it isn't smooth, filled where it is
	// (whether it found anything: read finer than its middle)
	bool line(const std::array<size_t, N> &cells, s32 lo, s32 hi);
	bool runs(const std::array<size_t, N> &cells, s32 lo, s32 hi);     // (one where land ends: each run of it a line)
	void straight(const std::array<size_t, N> &cells, s32 lo, s32 hi); // (filled from its ends)
	// a rectangle's inside (its edges decided): read finer where it isn't smooth, filled where it is
	void quad(s32 i0, s32 j0, s32 i1, s32 j1);
	// what its edges make a cell inside it: its height (sixteenths) and the read it takes the rest from; none where
	// they have no land
	struct Made
	{
		float height;
		size_t from;
	};
	std::optional<Made> madeAt(s32 i0, s32 j0, s32 i1, s32 j1, s32 i, s32 j) const;
	void patch(s32 i0, s32 j0, s32 i1, s32 j1); // (its inside filled from its edges)
	void fill(size_t k, float height, size_t from);
	float topOf(size_t k) const;

	const Ask &m_ask;
	std::vector<State> m_state;
	std::vector<char> m_land;
	std::vector<float> m_height; // sixteenths of a block, absolute: a read column's height · 16 + rise + 8
	std::vector<u32> m_from;     // each cell's nearest read: its materials, water and place
	std::vector<std::optional<terra::Column>> m_columns;
	size_t m_reads = 0;
};

// A read column moved to another height: its soil's layers with it, dry where its water's now under the ground
terra::Column movedTo(const terra::Column &from, float sixteenths);

} // namespace

Read of(const Ask &ask)
{
	return Surveyor(ask).take();
}

namespace {

Surveyor::Surveyor(const Ask &ask) :
	m_ask(ask), m_state((size_t)N * N, State::Open), m_land((size_t)N * N), m_height((size_t)N * N),
	m_from((size_t)N * N), m_columns((size_t)N * N)
{
	for (s32 kj = 0; kj < N; kj++)
		for (s32 ki = 0; ki < N; ki++)
			m_land[at(ki, kj)] = ask.land(ki - 1, kj - 1);
	if (ask.reading == Ask::Reading::Every) {
		for (size_t k = 0; k < m_state.size(); k++)
			read(k);
		return;
	}
	// the lines: the lattice's, and the two each side of each edge (the tile's own edge and the neighbour's past it),
	// each decided along itself alone from the same reads on it, so the tile on its other side, whose lines they also
	// are, decides each cell they share the same way
	std::array<size_t, N> cells{};
	for (const s32 l : LINES)
		for (int across = 0; across < 2; across++) {
			for (s32 p = 0; p < N; p++)
				cells[(size_t)p] = across ? at(l, p) : at(p, l);
			for (const s32 p : LINES)
				read(cells[(size_t)p]);
			for (size_t n = 0; n + 1 < LINES.size(); n++)
				line(cells, LINES[n], LINES[n + 1]);
		}
	for (size_t n = 0; n + 1 < LINES.size(); n++)
		for (size_t m = 0; m + 1 < LINES.size(); m++)
			quad(LINES[n], LINES[m], LINES[n + 1], LINES[m + 1]);
}

Read Surveyor::take()
{
	Read out{ std::move(m_columns), std::move(m_from), m_reads };
	for (size_t k = 0; k < m_state.size(); k++)
		if (m_state[k] == State::Filled)
			out.columns[k] = movedTo(*out.columns[out.from[k]], m_height[k]);
	return out;
}

void Surveyor::read(size_t k)
{
	if (m_state[k] != State::Open && m_state[k] != State::Filled)
		return;
	if (!m_land[k]) {
		m_state[k] = State::None;
		return;
	}
	const terra::Column c = m_ask.read((s32)(k % N) - 1, (s32)(k / N) - 1);
	m_height[k] = (float)(c.height * 16 + c.rise + 8);
	m_from[k] = (u32)k;
	m_columns[k] = c;
	m_state[k] = State::Read;
	m_reads++;
}

float Surveyor::topOf(size_t k) const
{
	const terra::Column &c = *m_columns[m_from[k]];
	const float ground = m_height[k] / 16;
	return c.water > c.height && (float)(c.water + 1) > ground ? (float)(c.water + 1) : ground;
}

bool Surveyor::wet(size_t k) const
{
	const terra::Column &c = *m_columns[m_from[k]];
	return c.water > c.height && (float)(c.water + 1) > m_height[k] / 16;
}

bool Surveyor::line(const std::array<size_t, N> &cells, s32 lo, s32 hi)
{
	if (hi - lo <= 1)
		return false;
	const size_t a = cells[(size_t)lo], b = cells[(size_t)hi];
	bool gap = m_state[a] == State::None || m_state[b] == State::None;
	for (s32 p = lo + 1; p < hi && !gap; p++)
		gap = !m_land[cells[(size_t)p]];
	if (gap)
		return runs(cells, lo, hi);
	if (m_ask.reading == Ask::Reading::Crossings) {
		straight(cells, lo, hi);
		return false;
	}
	// its middle read: finer where that's not between its ends (a bump, a step, a shore), filled where it is
	const s32 mid = (lo + hi) / 2;
	const size_t m = cells[(size_t)mid];
	read(m);
	const float f = (float)(mid - lo) / (float)(hi - lo);
	if (m_ask.reading == Ask::Reading::Changes
			&& (wet(a) != wet(m) || wet(m) != wet(b) || std::abs(topOf(m) - (topOf(a) * (1 - f) + topOf(b) * f)) > m_ask.limit)) {
		line(cells, lo, mid);
		line(cells, mid, hi);
		return true;
	}
	straight(cells, lo, mid);
	straight(cells, mid, hi);
	return false;
}

bool Surveyor::runs(const std::array<size_t, N> &cells, s32 lo, s32 hi)
{
	// each run of land between its ends: from an end that's land, or else from its own cell beside the gap, read
	bool found = false;
	for (s32 p = lo + 1; p < hi;) {
		if (!m_land[cells[(size_t)p]]) {
			read(cells[(size_t)p]); // (none there)
			p++;
			continue;
		}
		s32 q = p;
		while (q + 1 < hi && m_land[cells[(size_t)q + 1]])
			q++;
		const s32 from = p - 1 == lo && m_state[cells[(size_t)lo]] != State::None ? lo : p;
		const s32 to = q + 1 == hi && m_state[cells[(size_t)hi]] != State::None ? hi : q;
		read(cells[(size_t)from]);
		read(cells[(size_t)to]);
		found = line(cells, from, to) || found;
		p = q + 1;
	}
	return found;
}

void Surveyor::straight(const std::array<size_t, N> &cells, s32 lo, s32 hi)
{
	const size_t a = cells[(size_t)lo], b = cells[(size_t)hi];
	for (s32 p = lo + 1; p < hi; p++) {
		const float f = (float)(p - lo) / (float)(hi - lo);
		if (m_state[cells[(size_t)p]] == State::Open)
			fill(cells[(size_t)p], m_height[a] * (1 - f) + m_height[b] * f, f < 0.5f ? a : b);
	}
}

void Surveyor::quad(s32 i0, s32 j0, s32 i1, s32 j1)
{
	if (i1 - i0 <= 1 || j1 - j0 <= 1)
		return; // (nothing inside)
	// its middle read, and the lines through it: finer where its middle isn't what its edges make it (a hill, a
	// hollow) or the lines through it find something (a step, a river across), filled where none do. Where land ends
	// in it, only what there is of it is read and filled from (land's end is a region's seam: the region across draws
	// that ground)
	if (m_ask.reading == Ask::Reading::Crossings) {
		patch(i0, j0, i1, j1);
		return;
	}
	const s32 mi = (i0 + i1) / 2, mj = (j0 + j1) / 2;
	const size_t m = at(mi, mj);
	read(m);
	std::array<size_t, N> across{}, down{};
	for (s32 i = i0; i <= i1; i++)
		across[(size_t)i] = at(i, mj);
	for (s32 j = j0; j <= j1; j++)
		down[(size_t)j] = at(mi, j);
	bool finer = false;
	if (m_state[m] == State::Read && m_ask.reading == Ask::Reading::Changes) {
		const std::optional<Made> made = madeAt(i0, j0, i1, j1, mi, mj);
		finer = made && std::abs(m_height[m] - made->height) / 16 > m_ask.limit;
		for (const size_t k : { at(i0, j0), at(i1, j0), at(i0, j1), at(i1, j1), at(mi, j0), at(mi, j1), at(i0, mj), at(i1, mj) })
			finer = finer || (m_state[k] != State::None && wet(k) != wet(m));
	}
	// (all four lines, whatever the first finds: each decides its own cells)
	const bool lines[4] = { line(across, i0, mi), line(across, mi, i1), line(down, j0, mj), line(down, mj, j1) };
	if ((finer || lines[0] || lines[1] || lines[2] || lines[3]) && m_ask.reading == Ask::Reading::Changes) {
		quad(i0, j0, mi, mj);
		quad(mi, j0, i1, mj);
		quad(i0, mj, mi, j1);
		quad(mi, mj, i1, j1);
		return;
	}
	patch(i0, j0, mi, mj);
	patch(mi, j0, i1, mj);
	patch(i0, mj, mi, j1);
	patch(mi, mj, i1, j1);
}

std::optional<Surveyor::Made> Surveyor::madeAt(s32 i0, s32 j0, s32 i1, s32 j1, s32 i, s32 j) const
{
	const float u = (float)(i - i0) / (float)(i1 - i0), v = (float)(j - j0) / (float)(j1 - j0);
	const size_t nearest = at(u < 0.5f ? i0 : i1, v < 0.5f ? j0 : j1);
	const auto land = [&](s32 x, s32 y) { return m_state[at(x, y)] != State::None; };
	const auto h = [&](s32 x, s32 y) { return m_height[at(x, y)]; };
	if (land(i0, j0) && land(i1, j0) && land(i0, j1) && land(i1, j1) && land(i, j0) && land(i, j1) && land(i0, j) && land(i1, j)
			&& m_state[nearest] != State::None) {
		// its edges' heights carried in, less the corners' bilinear they count twice (a Coons patch)
		const float edges = (1 - v) * h(i, j0) + v * h(i, j1) + (1 - u) * h(i0, j) + u * h(i1, j);
		const float corners = (1 - u) * (1 - v) * h(i0, j0) + u * (1 - v) * h(i1, j0) + (1 - u) * v * h(i0, j1) + u * v * h(i1, j1);
		return Made{ edges - corners, nearest };
	}
	// land ends here: straight across between its edges' cells each way that are both land (or, where neither way is,
	// from those that are, the nearer weighing more)
	float sum = 0, weights = 0, closest = 1e9f;
	size_t from = 0;
	const auto nearer = [&](s32 x, s32 y) {
		const float d = (float)(std::abs(x - i) + std::abs(y - j));
		if (d < closest) {
			closest = d;
			from = at(x, y);
		}
	};
	if (land(i0, j) && land(i1, j)) {
		sum += (1 - u) * h(i0, j) + u * h(i1, j);
		weights++;
		nearer(i0, j);
		nearer(i1, j);
	}
	if (land(i, j0) && land(i, j1)) {
		sum += (1 - v) * h(i, j0) + v * h(i, j1);
		weights++;
		nearer(i, j0);
		nearer(i, j1);
	}
	if (weights == 0)
		for (const auto &[x, y] : { std::pair{ i, j0 }, std::pair{ i, j1 }, std::pair{ i0, j }, std::pair{ i1, j } })
			if (land(x, y)) {
				const float d = (float)(std::abs(x - i) + std::abs(y - j));
				sum += h(x, y) / d;
				weights += 1 / d;
				nearer(x, y);
			}
	if (weights == 0)
		return std::nullopt;
	return Made{ sum / weights, from };
}

void Surveyor::patch(s32 i0, s32 j0, s32 i1, s32 j1)
{
	for (s32 j = j0 + 1; j < j1; j++)
		for (s32 i = i0 + 1; i < i1; i++) {
			const size_t k = at(i, j);
			if (m_state[k] != State::Open)
				continue;
			if (!m_land[k]) {
				read(k); // (none there)
				continue;
			}
			const std::optional<Made> made = madeAt(i0, j0, i1, j1, i, j);
			if (made)
				fill(k, made->height, made->from);
			else
				read(k); // (no land on its edges to fill from)
		}
}

void Surveyor::fill(size_t k, float height, size_t from)
{
	m_height[k] = height;
	m_from[k] = m_from[from];
	m_state[k] = State::Filled;
}

terra::Column movedTo(const terra::Column &from, float sixteenths)
{
	terra::Column c = from;
	const s32 fine = (s32)std::lround(sixteenths);
	const s32 height = fine >> 4, by = height - from.height; // (floored: the block its ground's in)
	c.height = height;
	c.rise = (fine & 15) - 8;
	c.top_end += by;
	c.filler_end += by;
	c.soil_top += by;
	c.ground.terrain += by;
	c.ground.frac = fine & 15;
	if (c.water <= c.height || from.water <= from.height) {
		// (its water's under the ground here, or it had none)
		c.water = c.height;
		c.water_above = c.lava = false;
		c.ground.kind = terragen::Water::None;
	}
	return c;
}

} // namespace

} // namespace survey
} // namespace far
