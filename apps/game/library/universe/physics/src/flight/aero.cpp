// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/flight/aero.h"
#include "library/universe/physics/src/flight/sections.h"
#include <algorithm>
#include <array>
#include <optional>
#include <cmath>
#include <map>
#include <numeric>
#include <set>
#include <tuple>
#include <utility>

namespace physics {
namespace {

using namespace sections;

constexpr float PI_F = 3.14159265f;
constexpr int STRIPS_A_SURFACE = 8; // slices side by side that push as one

float smoothstep(float a, float b, float x)
{
	const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
	return t * t * (3 - 2 * t);
}

// A section where it is: which body, which slice, what it measures.
struct Placed
{
	Section sec;
	size_t body;
	int slice;
	Slice m;
	bool thin;            // a wing's, not a block in the wind
	bool slender;         // thin, but a fuselage's or a boom's (slenderAt)
};

// A wing so far: its sections' slices and how they spread.
struct Wing
{
	int ilo, ihi, flo, fhi, nlo, nhi;
	float area;
	std::set<int> slices;
};

// Two runs share most of the longer: a wing's next slice, not a boom meeting it.
bool alike(int alo, int ahi, int blo, int bhi)
{
	const int shared = std::min(ahi, bhi) - std::max(alo, blo);
	return shared * 2 >= std::max(ahi - alo, bhi - blo);
}

// Whether a thin section is a slender body's (sprint 144): its body no wider across the span, where
// the section's deepest, than twice as deep as it is there. A fuselage or a boom, sliced, reads as
// thin sections; its lift is a slender body's, as much as its girth, not a wing's.
bool slenderAt(const std::vector<Cells> &cells, std::array<int, 3> axes, float fsign, int slice, const Section &sec)
{
	const auto [s, f, n] = axes;
	const int fmid = (sec.flo() + sec.fhi()) / 2, at_f = fsign > 0 ? fmid : -fmid - 1;
	const int nmid = (sec.nlo() + sec.nhi()) / 2;
	std::vector<std::pair<int, int>> runs;
	for (const Cells &c : cells)
		if (c.lo[f] <= at_f && at_f < c.hi[f] && c.lo[n] <= nmid && nmid < c.hi[n])
			runs.push_back({ c.lo[s], c.hi[s] });
	std::sort(runs.begin(), runs.end());
	int lo = slice, hi = slice + 1;
	for (bool grew = true; grew;) {
		grew = false;
		for (const auto &[a, b] : runs)
			if (a <= hi && b >= lo && (a < lo || b > hi)) {
				lo = std::min(lo, a);
				hi = std::max(hi, b);
				grew = true;
			}
	}
	return hi - lo <= 2 * (sec.nhi() - sec.nlo());
}

} // namespace

std::vector<Aero> aeroOf(const std::vector<std::vector<aabb3f>> &bodies, v3f ahead)
{
	std::vector<Aero> out(bodies.size());
	std::optional<aabb3f> all;
	for (const auto &boxes : bodies)
		for (const aabb3f &b : boxes) {
			if (!all)
				all = b;
			all->addInternalBox(b);
		}
	if (!all)
		return out;
	const v3f size = all->getExtent();
	// a sixteenth, coarser for what's enormous (rubble of a hillside)
	float cell = 1 / 16.f;
	while (std::max({ size.X * size.Y, size.Y * size.Z, size.Z * size.X }) / (cell * cell) > 4e6f)
		cell *= 2;
	std::vector<std::vector<Cells>> cells(bodies.size());
	for (size_t k = 0; k < bodies.size(); k++) {
		if (bodies[k].empty())
			continue;
		aabb3f whole = bodies[k][0];
		for (const aabb3f &b : bodies[k]) {
			whole.addInternalBox(b);
			Cells c;
			for (int a = 0; a < 3; a++) {
				c.lo[a] = (int)std::lround(b.MinEdge[a] / cell);
				c.hi[a] = (int)std::lround(b.MaxEdge[a] / cell);
				if (c.hi[a] <= c.lo[a]) // finer than a cell: still something
					c.hi[a] = c.lo[a] + 1;
			}
			cells[k].push_back(c);
		}
		silhouettes(cells[k], cell, whole, out[k]);
		drags(cells[k], cell, out[k]);
	}

	int f = 2;
	if (std::abs(ahead.X) >= std::abs(ahead.Y) && std::abs(ahead.X) >= std::abs(ahead.Z))
		f = 0;
	else if (std::abs(ahead.Y) >= std::abs(ahead.Z))
		f = 1;
	const float fsign = ahead[f] < 0 ? -1 : 1;

	// what of each body's front silhouette is thin sections, which part the air rather than stop it
	std::vector<std::array<float, 2>> parted(bodies.size(), { 0, 0 });
	// spanning each way across the front: the other way is its normal
	for (int view = 0; view < 2; view++) {
		const int s = (f + 1 + view) % 3, n = (f + 2 - view) % 3;
		// every body's sections, slice by slice; along the chord counted from
		// the back, so a section reads the same either way round
		std::vector<Placed> placed;
		std::map<int, std::vector<size_t>> by_slice;
		for (size_t k = 0; k < bodies.size(); k++) {
			std::map<int, std::map<int, std::vector<std::pair<int, int>>>> strips;
			for (const Cells &c : cells[k]) {
				const int flo = fsign > 0 ? c.lo[f] : -c.hi[f], fhi = fsign > 0 ? c.hi[f] : -c.lo[f];
				for (int i = c.lo[s]; i < c.hi[s]; i++)
					for (int j = flo; j < fhi; j++)
						strips[i][j].push_back({ c.lo[n], c.hi[n] });
			}
			for (auto &[i, columns] : strips)
				for (Section &sec : sectionsOf(columns)) {
					const Slice m = measure(sec, cell);
					const bool thin = m.thickness < 0.6f;
					const bool slender = thin && slenderAt(cells[k], { s, f, n }, fsign, i, sec);
					by_slice[i].push_back(placed.size());
					placed.push_back({ std::move(sec), k, i, m, thin, slender });
				}
		}
		// thin sections joined into wings: along the span where their chords are
		// alike, and across bodies in one slice where they meet (an aileron and its wing)
		std::vector<size_t> parent(placed.size());
		std::iota(parent.begin(), parent.end(), 0);
		auto find = [&](size_t a) {
			while (parent[a] != a)
				a = parent[a] = parent[parent[a]];
			return a;
		};
		auto touch = [](const Section &a, const Section &b) { return a.nlo() <= b.nhi() && b.nlo() <= a.nhi(); };
		for (auto &[i, here] : by_slice) {
			const auto before = by_slice.find(i - 1);
			for (size_t x = 0; x < here.size(); x++) {
				const Placed &a = placed[here[x]];
				if (!a.thin)
					continue;
				for (size_t y = x + 1; y < here.size(); y++) {
					const Placed &b = placed[here[y]];
					// (meeting edge to edge, as an aileron meets its wing: not one through the other,
					// a tailplane through its tail cone)
					const int shared = std::min(a.sec.fhi(), b.sec.fhi()) - std::max(a.sec.flo(), b.sec.flo());
					if (b.thin && b.body != a.body && touch(a.sec, b.sec) && shared >= 0 && shared <= 2)
						parent[find(here[y])] = find(here[x]);
				}
				if (before != by_slice.end())
					for (size_t o : before->second) {
						const Placed &b = placed[o];
						if (b.thin && touch(a.sec, b.sec) && alike(a.sec.flo(), a.sec.fhi(), b.sec.flo(), b.sec.fhi()))
							parent[find(o)] = find(here[x]);
					}
			}
		}
		std::map<size_t, Wing> wings;
		for (size_t x = 0; x < placed.size(); x++) {
			const Placed &p = placed[x];
			if (!p.thin)
				continue;
			auto [it, fresh] = wings.try_emplace(find(x),
					Wing{ p.slice, p.slice, p.sec.flo(), p.sec.fhi(), p.sec.nlo(), p.sec.nhi(), 0, {} });
			Wing &w = it->second;
			w.ilo = std::min(w.ilo, p.slice);
			w.ihi = std::max(w.ihi, p.slice);
			w.flo = std::min(w.flo, p.sec.flo());
			w.fhi = std::max(w.fhi, p.sec.fhi());
			w.nlo = std::min(w.nlo, p.sec.nlo());
			w.nhi = std::max(w.nhi, p.sec.nhi());
			w.area += p.m.area;
			w.slices.insert(p.slice);
		}
		// a wing's halves either side of what it's through (a fuselage): one
		// wing, if they line up and what's between is no wider than they are
		for (bool joined = true; joined;) {
			joined = false;
			for (auto a = wings.begin(); a != wings.end() && !joined; ++a)
				for (auto b = std::next(a); b != wings.end() && !joined; ++b) {
					Wing &x = a->second, &y = b->second;
					const int gap = std::max(x.ilo, y.ilo) - std::min(x.ihi, y.ihi) - 1;
					const int spans = (x.ihi - x.ilo + 1) + (y.ihi - y.ilo + 1);
					if (gap < 0 || gap * 2 > spans || !alike(x.flo, x.fhi, y.flo, y.fhi)
							|| x.nlo > y.nhi + 2 || y.nlo > x.nhi + 2)
						continue;
					parent[find(b->first)] = find(a->first);
					x.ilo = std::min(x.ilo, y.ilo);
					x.ihi = std::max(x.ihi, y.ihi);
					x.flo = std::min(x.flo, y.flo);
					x.fhi = std::max(x.fhi, y.fhi);
					x.nlo = std::min(x.nlo, y.nlo);
					x.nhi = std::max(x.nhi, y.nhi);
					x.area += y.area;
					x.slices.insert(y.slices.begin(), y.slices.end());
					wings.erase(b);
					joined = true;
				}
		}
		// a wing's sweep (sprint 144): each half's quarter chords fitted to a line along the span,
		// how far they come ahead (+) or go back each way out, by its middle
		struct Fit { double w = 0, i = 0, f = 0, ii = 0, i_f = 0; };
		std::map<size_t, std::array<Fit, 2>> fits;
		for (size_t x = 0; x < placed.size(); x++) {
			const Placed &p = placed[x];
			if (!p.thin || p.slender)
				continue;
			const Wing &w = wings.at(find(x));
			const double i = (p.slice + 0.5) * cell, f = p.m.chord_at, a = p.m.area;
			Fit &fit = fits[find(x)][p.slice + 0.5f >= (w.ilo + w.ihi + 1) * 0.5f];
			fit.w += a;
			fit.i += a * i;
			fit.f += a * f;
			fit.ii += a * i * i;
			fit.i_f += a * i * f;
		}
		auto lineOf = [&](size_t wing, float at_s) {
			const Wing &w = wings.at(wing);
			const Fit &fit = fits[wing][at_s >= (w.ilo + w.ihi + 1) * 0.5f * cell];
			const double d = fit.w * fit.ii - fit.i * fit.i;
			// (a half a slice or two wide has no line to read)
			float k = d > 1e-9 * fit.w * fit.w ? float((fit.w * fit.i_f - fit.i * fit.f) / d) : 0;
			if (std::fabs(k) < 0.02f) // under a degree: sixteenths' noise, not a sweep
				k = 0;
			v3f line(0);
			line[s] = 1;
			line[f] = fsign * k;
			return line.normalize();
		};
		// a wing's aspect: tip to tip over its mean chord
		auto aspect = [&](size_t wing) {
			const Wing &w = wings.at(wing);
			const float span = (w.ihi - w.ilo + 1) * cell;
			const float chord = w.area / (w.slices.size() * cell);
			return span / chord;
		};
		// a surface for every few slices of a wing on each body
		struct Open
		{
			Surface sum{};
			float at_f = 0, at_n = 0, at_s = 0;
			int strips = 0;
		};
		using Key = std::tuple<size_t, size_t, bool>; // its wing, its body, whether slender
		std::map<Key, Open> open;
		auto close = [&](Key key) {
			Open &o = open[key];
			if (o.strips == 0)
				return;
			const float a = o.sum.area;
			Surface r = o.sum;
			r.incidence /= a;
			r.camber /= a;
			r.thickness /= a;
			r.at[f] = fsign * o.at_f / a;
			r.at[n] = o.at_n / a;
			r.at[s] = o.at_s / a;
			r.normal = v3f(0);
			r.normal[n] = 1;
			r.chord = v3f(0);
			r.chord[f] = fsign;
			const auto [wing, body, slender] = key;
			r.aspect = slender ? o.sum.aspect / a : aspect(wing);
			r.span = o.strips * cell;
			r.line = slender ? v3f(0) : lineOf(wing, r.at[s]);
			out[body].surfaces.push_back(r);
			o = Open{};
		};
		for (auto &[i, here] : by_slice)
			for (size_t x : here) {
				const Placed &p = placed[x];
				if (!p.thin)
					continue;
				if (p.m.thickness < 0.3f)
					parted[p.body][view] += (p.sec.nhi() - p.sec.nlo()) * cell * cell;
				const Key key{ find(x), p.body, p.slender };
				Open &o = open[key];
				o.sum.area += p.m.area;
				o.sum.incidence += p.slender ? 0 : p.m.incidence * p.m.area;
				o.sum.camber += p.slender ? 0 : p.m.camber * p.m.area;
				// a slender strip's aspect is its own: as wide as it's deep, over its length
				o.sum.aspect += float(p.sec.nhi() - p.sec.nlo()) / float(p.sec.fhi() - p.sec.flo()) * p.m.area;
				o.sum.thickness += p.m.thickness * p.m.area;
				o.at_f += p.m.chord_at * p.m.area;
				o.at_n += p.m.across_at * p.m.area;
				o.at_s += (i + 0.5f) * cell * p.m.area;
				if (++o.strips >= STRIPS_A_SURFACE)
					close(key);
			}
		for (auto &[key, o] : open)
			close(key);
	}
	// each wing shown twice is still shown once; the blunt ends of it remain
	for (size_t k = 0; k < bodies.size(); k++) {
		const float was = out[k].shown[f];
		out[k].shown[f] = std::max(was - std::max(parted[k][0], parted[k][1]), was * 0.1f);
		// and what it drags like that way, as much less
		for (float &d : out[k].drags[f])
			d *= was > 0 ? out[k].shown[f] / was : 1;
	}
	return out;
}

Aero aeroOf(const std::vector<aabb3f> &boxes, v3f ahead)
{
	return aeroOf(std::vector<std::vector<aabb3f>>{ boxes }, ahead)[0];
}

Coefficients coefficients(const Surface &s, float alpha, float sweep, float mach)
{
	// how much lift each radian brings: a long straight wing's 2π, less the more the air spills
	// round its tips, and less again as it's swept
	// (DATCOM's: a long wing's 2π, a slender one's πA/2, Jones's)
	const float A = std::max(s.aspect, 0.01f);
	const float slope = 2 * PI_F * A / (2 + std::sqrt(A * A + 4)) * sweep;
	const float flow = alpha + s.incidence + 2 * s.camber;
	// a thin plate lets go early, a rounder one holds on longer
	const float stall = (10 + 6 * std::min(s.thickness / 0.15f, 1.f)) * PI_F / 180;
	const float gone = smoothstep(stall, stall + 10 * PI_F / 180, std::abs(flow));
	// the air parted round a plate: flat on, pushed along its normal
	const float plate = 2 * std::sin(flow) * std::abs(std::cos(flow));
	const float blunt = 1 - smoothstep(0.3f, 0.6f, s.thickness);
	const float lift = ((1 - gone) * slope * flow + gone * plate) * blunt;
	// its friction, and more the thicker it is: what's in the way of the air (aeroOf)
	const float friction = 0.01f + 0.1f * std::min(s.thickness, 0.6f);
	// near the speed of sound, shocks: past where its drag diverges (Korn's: thinner, more swept
	// and lifting less, later), more by the fourth power of how far past (Lock's)
	float wave = 0;
	if (mach > 0.5f) {
		const v3f straight = s.normal.crossProduct(s.chord).normalize();
		const float c = s.line.getLengthSQ() < 0.5f ? 1 : std::clamp(std::fabs(s.line.dotProduct(straight)), 0.3f, 1.f);
		const float diverges = 0.87f / c - s.thickness / (c * c) - std::fabs(lift) / (10 * c * c * c);
		const float critical = diverges - 0.108f; // (Lock's: where the rise is 0.002 by then)
		if (mach > critical)
			wave = 20 * std::pow(mach - critical, 4.f);
	}
	return { lift, friction + wave + lift * lift / (PI_F * 0.8f * std::max(s.aspect, 0.1f)) };
}

float bluntRise(float mach)
{
	const float past = std::max(0.f, mach - 0.6f) / 0.4f;
	return 1 + 3 * past * past;
}

float sweepOf(const Surface &s, v3f flow)
{
	if (s.line.getLengthSQ() < 0.5f)
		return 1;
	// the air in its plane: the cosine of the angle it crosses a line at, off square
	const v3f in = flow - s.normal * flow.dotProduct(s.normal);
	const float all = in.getLength();
	if (all < 1e-4f)
		return 1;
	const auto crossing = [&](v3f line) { return std::max((in - line * in.dotProduct(line)).getLength() / all, 0.2f); };
	// DATCOM's slope's denominator: the slope's 2πA over it
	const float A = s.aspect;
	const auto datcom = [&](float c) { return 2 + std::sqrt(4 + A * A / (c * c)); };
	const v3f straight = s.normal.crossProduct(s.chord).normalize();
	return datcom(crossing(straight)) / datcom(crossing(s.line));
}

bool centreOfLift(const std::vector<Aero> &bodies, v3f up, v3f &centre)
{
	float weight = 0;
	v3f sum(0);
	for (const Aero &a : bodies)
		for (const Surface &s : a.surfaces) {
			// what's on its side answers a change of pitch not at all
			const float level = std::abs(s.normal.dotProduct(up));
			const float answers = s.area * level * s.aspect / (s.aspect + 2);
			sum += s.at * answers;
			weight += answers;
		}
	if (weight <= 0)
		return false;
	centre = sum / weight;
	return true;
}

} // namespace physics
