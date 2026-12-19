// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/aim.h"
#include "src/client/views/game/plants/catalogue.h"
#include "src/client/views/game/plants/found.h"
#include "src/client/views/game/plants/place.h"
#include "src/engine/runtime/game/picked/picked.h"
#include "src/engine/platform/util/math/numeric.h"
#include <cmath>

namespace plants {

namespace {

// Nodes either side of the shootline a plant's foot may be and still be tried (a tree's crown round and over its foot)
const float CROWN_ROUND = 12;
// The detail its mesh is tried at: the finest made (Catalogue::held takes the nearest there is)
const s32 GRAIN = 16;
// BS an outline stands off the plant
const float OUTLINE = 0.002f * BS;

std::optional<float> crossing(const v3f &from, const v3f &to, const v3f &a, const v3f &b, const v3f &c);
std::optional<float> nearestQuad(const flora::mesh::Mesh &mesh, const v3f &from, const v3f &to);
aabb3f turnedBox(const aabb3f &box, const core::matrix4 &m);
std::optional<float> entering(const aabb3f &box, const v3f &from, const v3f &to);

} // namespace

std::optional<Aim::Hit> Aim::along(const core::line3d<f32> &shootline, const PointedThing &found)
{
	m_aimed.reset();
	const float length = shootline.getLength();
	if (length <= 0)
		return std::nullopt;
	// (what the map's ray hit first stands in front: a plant behind a wall isn't pointed at)
	float before = found.type == POINTEDTHING_NOTHING ? length : std::sqrt(found.distanceSq);
	const std::vector<v3f> points{ shootline.start / BS, shootline.getMiddle() / BS, shootline.end / BS };
	std::optional<Hit> best;
	// (a tree's fruit hangs well off its foot: they're looked for further round)
	for (const Standing &p : o.found.near(points, length / BS / 2 + CROWN_ROUND)) {
		const bool crown = p.sprig.crown();
		const Catalogue::Kind kind = crown ? Catalogue::Kind::Crown : Catalogue::Kind::Whole;
		// (one picked from until its own mesh is made: as it was, its fruit the same boxes)
		std::optional<Catalogue::Held> held = o.catalogue.held(p.sprig.forest, p.sprig.id, kind, GRAIN, p.picked);
		if (!held && !p.picked.empty())
			held = o.catalogue.held(p.sprig.forest, p.sprig.id, kind, GRAIN);
		if (!held)
			continue; // (not made yet: it isn't drawn either)
		// its mesh (blocks from its foot's floor) to the map (BS), and back
		core::matrix4 node;
		node.setScale(BS);
		node.setTranslation(intToFloat(p.foot, BS));
		const core::matrix4 stood = standing(p.sprig, p.floor), placed = node * stood;
		core::matrix4 back;
		if (!placed.getInverse(back))
			continue;
		v3f from = shootline.start, to = shootline.end;
		back.transformVect(from);
		back.transformVect(to);
		core::matrix4 shape;
		shape.setScale(BS);
		const auto hit = [&](float t, const aabb3f &round, std::optional<u16> fruit) {
			before = t * length;
			aabb3f box = turnedBox(round, shape * stood);
			box.MinEdge -= v3f(OUTLINE);
			box.MaxEdge += v3f(OUTLINE);
			const v3f point = shootline.start + shootline.getVector() * t;
			best = Hit{ PointedThing(p.foot, p.foot, p.foot, point, v3f(0, 1, 0), 0, before * before, PointabilityType::POINTABLE),
				box };
			m_aimed = fruit ? std::optional<Fruit>(Fruit{ p.foot, *fruit }) : std::nullopt;
		};
		// its fruit still on it
		const std::vector<aabb3f> &fruits = held->made->fruits;
		const std::vector<bool> gone = picked::read(p.picked);
		for (size_t f = 0; f < fruits.size(); f++) {
			if (f < gone.size() && gone[f])
				continue;
			const std::optional<float> t = entering(fruits[f], from, to);
			if (t && *t * length < before)
				hit(*t, fruits[f], (u16)f);
		}
		// a small plant itself, where its quads are
		if (crown || !held->made->box.intersectsWithLine(core::line3d<f32>(from, to)))
			continue;
		const std::optional<float> t = nearestQuad(held->made->mesh, from, to);
		if (t && *t * length < before)
			hit(*t, held->made->box, std::nullopt);
	}
	return best;
}

namespace {

// Where the segment from → to crosses the triangle a b c, as its share of the way (0..1); none if it doesn't
// (Möller–Trumbore, either face)
std::optional<float> crossing(const v3f &from, const v3f &to, const v3f &a, const v3f &b, const v3f &c)
{
	const v3f dir = to - from, ab = b - a, ac = c - a;
	const v3f p = dir.crossProduct(ac);
	const float det = ab.dotProduct(p);
	if (std::fabs(det) < 1e-9f)
		return std::nullopt;
	const float inv = 1 / det;
	const v3f s = from - a;
	const float u = s.dotProduct(p) * inv;
	if (u < 0 || u > 1)
		return std::nullopt;
	const v3f q = s.crossProduct(ab);
	const float v = dir.dotProduct(q) * inv;
	if (v < 0 || u + v > 1)
		return std::nullopt;
	const float t = ac.dotProduct(q) * inv;
	if (t < 0 || t > 1)
		return std::nullopt;
	return t;
}

// The nearest of a mesh's quads the segment crosses, as its share of the way
std::optional<float> nearestQuad(const flora::mesh::Mesh &mesh, const v3f &from, const v3f &to)
{
	std::optional<float> best;
	for (const flora::mesh::Quad &quad : mesh.quads) {
		const auto at = [&](int i) { return v3f(quad.corner[i][0], quad.corner[i][1], quad.corner[i][2]); };
		for (const std::optional<float> t : { crossing(from, to, at(0), at(1), at(2)), crossing(from, to, at(0), at(2), at(3)) })
			if (t && (!best || *t < *best))
				best = t;
	}
	return best;
}

// A box through a transform, as the box round its corners (it's turned a quarter at a time, so it stays a box)
aabb3f turnedBox(const aabb3f &box, const core::matrix4 &m)
{
	v3f corners[8];
	box.getEdges(corners);
	v3f first = corners[0];
	m.transformVect(first);
	aabb3f out(first);
	for (v3f c : corners) {
		m.transformVect(c);
		out.addInternalPoint(c);
	}
	return out;
}

// Where along from → to (0..1) it enters the box, if it does: the slabs' latest entry before their earliest exit
std::optional<float> entering(const aabb3f &box, const v3f &from, const v3f &to)
{
	float in = 0, out = 1;
	const float a[3] = { from.X, from.Y, from.Z }, d[3] = { to.X - from.X, to.Y - from.Y, to.Z - from.Z };
	const float lo[3] = { box.MinEdge.X, box.MinEdge.Y, box.MinEdge.Z }, hi[3] = { box.MaxEdge.X, box.MaxEdge.Y, box.MaxEdge.Z };
	for (int k = 0; k < 3; k++) {
		if (std::fabs(d[k]) < 1e-9f) {
			if (a[k] < lo[k] || a[k] > hi[k])
				return std::nullopt;
			continue;
		}
		float t0 = (lo[k] - a[k]) / d[k], t1 = (hi[k] - a[k]) / d[k];
		if (t0 > t1)
			std::swap(t0, t1);
		in = std::max(in, t0);
		out = std::min(out, t1);
		if (in > out)
			return std::nullopt;
	}
	return in;
}

} // namespace

} // namespace plants
