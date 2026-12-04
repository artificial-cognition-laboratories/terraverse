// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/physics/shapes.h"

#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <algorithm>

namespace physics::detail::shapes {

RefConst<Shape> compound(std::vector<std::pair<Vec3, Ref<ShapeSettings>>> &parts, const JPH::Quat &turn)
{
	if (parts.size() == 1) {
		RotatedTranslatedShapeSettings one(parts[0].first, turn, parts[0].second);
		return made(one);
	}
	StaticCompoundShapeSettings all;
	for (auto &[at, s] : parts)
		all.AddShape(at, turn, s);
	return made(all);
}

Ref<ShapeSettings> box(const aabb3f &b, float density)
{
	const Vec3 half = vec(b.getExtent() * 0.5f);
	const float least = half.ReduceMin();
	if (!(least > 0))
		throw PhysicsError("physics: a box with no size");
	// rounding its corners off by more than it is thick isn't allowed
	auto *s = new BoxShapeSettings(half, std::min(0.01f, least * 0.5f));
	s->SetDensity(density);
	return s;
}

float volume(const aabb3f &b)
{
	const v3f e = b.getExtent();
	return e.X * e.Y * e.Z;
}

} // namespace physics::detail::shapes
