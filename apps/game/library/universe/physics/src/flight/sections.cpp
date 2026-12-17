// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/flight/sections.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace physics::sections {

std::vector<Section> sectionsOf(std::map<int, std::vector<std::pair<int, int>>> &columns)
{
	std::vector<Section> done, open;
	int last = 0;
	for (auto &[f, runs] : columns) {
		std::sort(runs.begin(), runs.end());
		std::vector<std::pair<int, int>> merged;
		for (const auto &r : runs) {
			if (!merged.empty() && r.first <= merged.back().second)
				merged.back().second = std::max(merged.back().second, r.second);
			else
				merged.push_back(r);
		}
		if (f != last + 1) {
			done.insert(done.end(), open.begin(), open.end());
			open.clear();
		}
		std::vector<Section> next;
		for (const auto &m : merged) {
			// on from the section it touches; a stair's next step touches
			auto it = std::find_if(open.begin(), open.end(), [&](const Section &s) {
				const Column &c = s.columns.back();
				return m.first <= c.hi && c.lo <= m.second;
			});
			Section s;
			if (it != open.end()) {
				s = std::move(*it);
				open.erase(it);
			}
			s.columns.push_back({ f, m.first, m.second });
			next.push_back(std::move(s));
		}
		done.insert(done.end(), open.begin(), open.end());
		open = std::move(next);
		last = f;
	}
	done.insert(done.end(), open.begin(), open.end());
	return done;
}


Slice measure(const Section &s, float cell)
{
	// the middle line, fitted straight: its slope is the incidence, how far
	// its middle stands off that is its camber
	float n = 0, fx = 0, nx = 0, ff = 0, fn = 0;
	int thick = 0;
	for (const Column &c : s.columns) {
		const float f = c.f + 0.5f, m = (c.lo + c.hi) * 0.5f;
		n++;
		fx += f;
		nx += m;
		ff += f * f;
		fn += f * m;
		thick = std::max(thick, c.hi - c.lo);
	}
	const float denom = n * ff - fx * fx;
	const float slope = denom > 0 ? (n * fn - fx * nx) / denom : 0;
	const float mf = fx / n, mn = nx / n;
	float bow = 0;
	for (const Column &c : s.columns)
		if (std::abs(c.f + 0.5f - mf) < std::max(1.f, n / 4))
			bow = std::max(bow, (c.lo + c.hi) * 0.5f - (mn + slope * (c.f + 0.5f - mf)));
	const float chord = n * cell;
	Slice out;
	out.chord = chord;
	out.area = chord * cell;
	out.incidence = std::atan(slope);
	out.camber = bow * cell / chord;
	out.thickness = thick * cell / chord;
	const float quarter = s.fhi() - n / 4; // from its front
	out.chord_at = quarter * cell;
	out.across_at = (mn + slope * (quarter - mf)) * cell;
	out.along_at = 0;
	return out;
}

// Each way its cells show along each axis: how much, and where its middle is.
void silhouettes(const std::vector<Cells> &cells, float cell, const aabb3f &whole, Aero &out)
{
	for (int axis = 0; axis < 3; axis++) {
		const int u = (axis + 1) % 3, w = (axis + 2) % 3;
		std::map<int, std::vector<std::pair<int, int>>> rows;
		for (const Cells &c : cells)
			for (int i = c.lo[u]; i < c.hi[u]; i++)
				rows[i].push_back({ c.lo[w], c.hi[w] });
		double area = 0, mu = 0, mw = 0;
		for (auto &[i, runs] : rows) {
			std::sort(runs.begin(), runs.end());
			int at = runs[0].first, end = runs[0].first;
			auto close = [&]() {
				const double n = end - at;
				area += n;
				mu += n * (i + 0.5);
				mw += n * (at + end) * 0.5;
			};
			for (const auto &r : runs) {
				if (r.first > end) {
					close();
					at = r.first;
					end = r.first;
				}
				end = std::max(end, r.second);
			}
			close();
		}
		out.shown[axis] = (float)area * cell * cell;
		v3f centre = whole.getCenter();
		if (area > 0) {
			centre[u] = (float)(mu / area) * cell;
			centre[w] = (float)(mw / area) * cell;
		}
		out.centre[axis] = centre;
	}
}

void drags(const std::vector<Cells> &cells, float cell, Aero &out)
{
	// a surface's share of a face's push by how square on it meets the air
	// (Newton's: the cosine squared of its slope), and the wake's behind it
	constexpr float WAKE = 0.25f, FRICTION = 0.005f;
	for (int axis = 0; axis < 3; axis++) {
		const int u = (axis + 1) % 3, w = (axis + 2) % 3;
		if (cells.empty()) {
			out.drags[axis][0] = out.drags[axis][1] = 0;
			continue;
		}
		int ulo = cells[0].lo[u], uhi = cells[0].hi[u], wlo = cells[0].lo[w], whi = cells[0].hi[w];
		for (const Cells &c : cells) {
			ulo = std::min(ulo, c.lo[u]);
			uhi = std::max(uhi, c.hi[u]);
			wlo = std::min(wlo, c.lo[w]);
			whi = std::max(whi, c.hi[w]);
		}
		const int nu = uhi - ulo, nw = whi - wlo;
		constexpr int NONE = std::numeric_limits<int>::min();
		// how far along the axis it reaches at each bit of its silhouette, at its + end and its −
		std::vector<int> most((size_t)nu * nw, NONE), least((size_t)nu * nw, NONE);
		for (const Cells &c : cells)
			for (int i = c.lo[u]; i < c.hi[u]; i++)
				for (int j = c.lo[w]; j < c.hi[w]; j++) {
					const size_t k = (size_t)(i - ulo) * nw + (j - wlo);
					most[k] = most[k] == NONE ? c.hi[axis] : std::max(most[k], c.hi[axis]);
					least[k] = least[k] == NONE ? -c.lo[axis] : std::max(least[k], -c.lo[axis]);
				}
		// a surface's slope across the air: its depth's change two bits either way, a
		// sixteenth's stairs smoothed; at its edge, toward what's there
		const auto squareOn = [&](const std::vector<int> &depth, int i, int j) {
			const auto at = [&](int a, int b) { return a < 0 || b < 0 || a >= nu || b >= nw ? NONE : depth[(size_t)a * nw + b]; };
			const int here = depth[(size_t)i * nw + j];
			const auto slope = [&](int da, int db) {
				for (int r = 2; r >= 1; r--) {
					const int p = at(i + da * r, j + db * r), m = at(i - da * r, j - db * r);
					if (p != NONE && m != NONE)
						return float(p - m) / (2 * r);
					if (p != NONE)
						return float(p - here) / r;
					if (m != NONE)
						return float(here - m) / r;
				}
				return 0.f;
			};
			const float su = slope(1, 0), sw = slope(0, 1);
			return 1 / (1 + su * su + sw * sw);
		};
		float sums[2] = { 0, 0 }; // facing +, facing −
		for (int i = 0; i < nu; i++)
			for (int j = 0; j < nw; j++)
				if (most[(size_t)i * nw + j] != NONE) {
					sums[0] += squareOn(most, i, j);
					sums[1] += squareOn(least, i, j);
				}
		const float a = cell * cell;
		// and the air rubbing along what lies along it, both faces of each: riveted sheet's
		const float rubbed = FRICTION * 2 * (out.shown[u] + out.shown[w]);
		out.drags[axis][0] = (sums[0] + WAKE * sums[1]) * a + rubbed; // going +: its + face meets the air
		out.drags[axis][1] = (sums[1] + WAKE * sums[0]) * a + rubbed;
	}
}

} // namespace physics::sections
