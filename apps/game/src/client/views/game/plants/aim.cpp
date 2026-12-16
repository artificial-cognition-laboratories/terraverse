// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/aim.h"
#include "src/client/views/game/plants/catalogue.h"
#include "src/client/views/game/plants/found.h"
#include "src/client/views/game/plants/place.h"
#include "src/shared/util/math/numeric.h"
#include <cmath>

namespace plants {

namespace {

// Nodes either side of the shootline a plant's foot may be and still be tried (a bush's reach round its foot)
const float ROUND = 2.5f;
// The detail its mesh is tried at: the finest made (Catalogue::held takes the nearest there is)
const s32 GRAIN = 16;
// BS an outline stands off the plant
const float OUTLINE = 0.002f * BS;

std::optional<float> crossing(const v3f &from, const v3f &to, const v3f &a, const v3f &b, const v3f &c);
std::optional<float> nearestQuad(const flora::mesh::Mesh &mesh, const v3f &from, const v3f &to);
aabb3f turnedBox(const aabb3f &box, const core::matrix4 &m);

} // namespace

std::optional<Aim::Hit> Aim::along(const core::line3d<f32> &shootline, const PointedThing &found) const
{
	const float length = shootline.getLength();
	if (length <= 0)
		return std::nullopt;
	// (what the map's ray hit first stands in front: a plant behind a wall isn't pointed at)
	float before = found.type == POINTEDTHING_NOTHING ? length : std::sqrt(found.distanceSq);
	const std::vector<v3f> points{ shootline.start / BS, shootline.getMiddle() / BS, shootline.end / BS };
	std::optional<Hit> best;
	for (const Standing &p : o.found.near(points, length / BS / 2 + ROUND)) {
		if (p.sprig.crown())
			continue;
		const std::optional<Catalogue::Held> held = o.catalogue.held(p.sprig.forest, p.sprig.id, Catalogue::Kind::Whole, GRAIN);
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
		if (!held->made->box.intersectsWithLine(core::line3d<f32>(from, to)))
			continue;
		const std::optional<float> t = nearestQuad(held->made->mesh, from, to);
		if (!t || *t * length >= before)
			continue;
		before = *t * length;
		core::matrix4 shape;
		shape.setScale(BS);
		aabb3f box = turnedBox(held->made->box, shape * stood);
		box.MinEdge -= v3f(OUTLINE);
		box.MaxEdge += v3f(OUTLINE);
		const v3f point = shootline.start + shootline.getVector() * *t;
		best = Hit{ PointedThing(p.foot, p.foot, p.foot, point, v3f(0, 1, 0), 0, before * before, PointabilityType::POINTABLE),
			box };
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

} // namespace

} // namespace plants
