// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/leaf/leaf.h"
#include "library/universe/worlds/gen/flora/floragen/src/common/maths.h"

namespace flora::leaf {

namespace {

const fix LEAF_STEP = HALF;     // a leaf is laid half a voxel a step
const fix TINY = R(150);        // a leaf shorter than this (voxels) is a needle
const fix LEAFLET = R(55);      // a feathered leaf's leaflets: their angle off its rib, radians...
const fix LEAFLET_WIDE = R(30); // ...their width, of their length
const fix FAN_LEAFLET_WIDE = R(14);
const fix FAN_SPAN = R(240);    // a fan's spread, radians, at its widest
const fix HEART_TO = R(22);     // a heart base's lobes reach this far along the blade
const fix TEETH_DEEP = R(30);   // of the half-width
const fix SPLIT_KEEP = R(25), SPLIT_GAP = R(32); // a split runs in to this of the half-width; this share of each step is cut
const fix HOLE_IN = R(35), HOLE_OUT = R(62), HOLE_GAP = R(30);
const fix CUPPED = R(35);       // how far a cupped leaf's edges rise, of its half-width
const fix STRIPES = R(45);      // a patterned leaf's bands, of a step
const V DOWN{ 0, -ONE, 0 };

fix fraction01(fix v) { return v & (ONE - 1); }

// Lays one leaf's cells, in order: where two fall on one voxel the first laid of equal rank shows.
class Layer
{
public:
	explicit Layer(const Form &form) : f(form) {}

	std::vector<Cell> leaf(V at, V out, fix size);

private:
	const Form &f;
	std::vector<Cell> m_cells;

	void set(V at, Part part) { m_cells.push_back({ at, part }); }
	fix outline(fix b) const;
	void blade(V at, V dir, V side, fix length, fix wide, bool whole);
	void fan(V pos, V way, V side, fix size);
	void feathered(V pos, V way, V side, fix size);
};

} // namespace

std::vector<Cell> cells(const Form &form, V at, V out, fix size)
{
	return Layer(form).leaf(at, out, size);
}

namespace {

std::vector<Cell> Layer::leaf(V at, V out, fix size)
{
	if (size < TINY) {
		// (a needle or a scale: a short run of leaf off its twig, so a crown of them reads as one)
		set(at + out, Part::Leaf);
		set(at + scaled(out, toFix(2)), Part::Leaf);
		return std::move(m_cells);
	}
	const fix stalk = mul(size, f.stalk);
	V pos = at, way = out;
	// the stalk, bending with the leaf
	for (fix s = 0; s < stalk; s += LEAF_STEP) {
		const fix b = div(s, stalk + size);
		way = unit(out + scaled(DOWN, mul(f.droop, mul(b, sqrt(b)))), out);
		pos = pos + scaled(way, LEAF_STEP);
		set(pos, Part::Flesh);
	}
	const V side = unit(cross({ 0, ONE, 0 }, way), V{ ONE, 0, 0 });
	if (f.compound == 0)
		blade(pos, way, side, size, mul(size, f.width) / 2, true);
	else if (f.compound == 2)
		fan(pos, way, side, size);
	else
		feathered(pos, way, side, size);
	return std::move(m_cells);
}

// A fan: leaflets spread from the stalk's end, in its plane.
void Layer::fan(V pos, V way, V side, fix size)
{
	const int32_t n = std::max(3, f.leaflets);
	const fix span = mul(FAN_SPAN, f.width);
	for (int32_t k = 0; k < n; k++) {
		const fix a = -span / 2 + (fix)((int64_t)span * k / (n - 1));
		fix as, ac;
		sincos(a, as, ac);
		const V d = unit(scaled(way, ac) + scaled(side, as), way);
		blade(pos, d, unit(cross({ 0, ONE, 0 }, d), side), size, mul(size, FAN_LEAFLET_WIDE) / 2, false);
	}
}

// Feathered: a rib, and leaflets in pairs along it, longest where the outline's widest.
void Layer::feathered(V pos, V way, V side, fix size)
{
	const int32_t n = std::max(2, f.leaflets / 2);
	V rib = pos;
	int32_t placed = 0;
	for (fix s = 0; s <= size; s += LEAF_STEP) {
		const fix b = div(s, size);
		const V d = unit(way + scaled(DOWN, mul(f.droop, mul(b, sqrt(b)))), way);
		rib = rib + scaled(d, LEAF_STEP);
		set(rib, Part::Flesh);
		if (b * n < toFix(placed) || placed >= n)
			continue;
		placed++;
		const fix leaflet = mul(mul(mul(size, f.width), R(160)), maxx(outline(b), R(15)));
		const V across = unit(cross({ 0, ONE, 0 }, d), side);
		for (const int sign : { -1, 1 }) {
			fix ls, lc;
			sincos(LEAFLET, ls, lc);
			const V ld = unit(scaled(d, lc) + scaled(across, sign * ls), d);
			blade(rib, ld, unit(cross({ 0, ONE, 0 }, ld), across), leaflet, mul(leaflet, LEAFLET_WIDE) / 2, false);
		}
	}
}

// The blade's half-width at `b` (0 its base .. 1 its tip), of the whole leaf's widest.
fix Layer::outline(fix b) const
{
	fix w;
	if (b < f.widest)
		w = sqrt(sin(mul(HALF_PI, div(b, f.widest))));
	else {
		const fix x = div(b - f.widest, ONE - f.widest);
		w = x <= 0 ? ONE : ONE - pow(maxx(x, 1), f.point);
	}
	if (f.heart > 0 && b < HEART_TO)
		w = maxx(w, mul(f.heart, ONE - div(b, HEART_TO)));
	if (f.lobes > 0)
		w = mul(w, ONE - mul(f.cut, HALF - cos(mul(mul(TWO_PI, b), f.lobes)) / 2));
	return maxx(w, 0);
}

// A blade from `at` along `dir`, its sides toward `side`: `length` voxels, `wide` its widest half-width.
// `whole`: its edge is cut as the form says (leaflets aren't).
void Layer::blade(V at, V dir, V side, fix length, fix wide, bool whole)
{
	const int32_t thick = std::max(1, f.thick);
	const fix steps = maxx(div(length, R(300)), toFix(3)); // splits and holes: one each this many voxels
	V pos = at;
	for (fix s = 0; s <= length; s += LEAF_STEP) {
		const fix b = div(s, length);
		const V way = unit(dir + scaled(DOWN, mul(f.droop, mul(b, sqrt(b)))), dir);
		pos = pos + scaled(way, LEAF_STEP);
		const fix w = mul(wide, outline(b));
		const fix cut = fraction01(mul(b, steps));
		for (fix v = -w; v <= w; v += LEAF_STEP) {
			const fix across = w > 0 ? div(fabsx(v), w) : 0;
			if (whole) {
				if (f.teeth > 0 && across > ONE - mul(mul(f.teeth, TEETH_DEEP), fraction01(mul(s, R(50)))))
					continue;
				if (f.splits > 0 && across > ONE - mul(f.splits, ONE - SPLIT_KEEP) && cut < SPLIT_GAP)
					continue;
				if (f.holes > 0 && across > HOLE_IN && across < HOLE_OUT && fraction01(cut + HALF) < mul(f.holes, HOLE_GAP))
					continue;
			}
			// its rib, and its pattern: bands across, in its second colour
			Part part = Part::Leaf;
			if (fabsx(v) < R(60) && wide > R(250) && f.variegate > R(4))
				part = Part::Vein;
			else if (f.variegate > R(20) && wide > R(150) && fraction01(mul(s, R(30))) < mul(f.variegate, STRIPES) && across < R(80))
				part = Part::Vein;
			const V point = pos + scaled(side, v) + V{ 0, mul(mul(f.curl, CUPPED), mul(across, fabsx(v))), 0 };
			for (int32_t k = 0; k < thick; k++)
				set(point + V{ 0, -toFix(k), 0 }, part);
		}
	}
}

} // namespace

} // namespace flora::leaf
