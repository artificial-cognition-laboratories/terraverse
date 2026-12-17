// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/rigid/shapes.h"

#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <algorithm>
#include <cmath>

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

RefConst<Shape> rods(const std::vector<Rod> &rods, float mass)
{
	const auto volumeOf = [](const Rod &r) {
		const float length = (r.b - r.a).getLength();
		return core::PI * r.radius * r.radius * (length + 4.f / 3 * r.radius);
	};
	float shared = 0;
	for (const Rod &r : rods) {
		if (!(r.radius > 0) || !std::isfinite(r.radius))
			throw PhysicsError("physics: a rod with no radius");
		if (r.density <= 0)
			shared += volumeOf(r);
	}
	const float density = shared > 0 ? mass / shared : 0;
	std::vector<std::pair<Vec3, Ref<ShapeSettings>>> parts;
	for (const Rod &r : rods) {
		const v3f along = r.b - r.a;
		const float half = along.getLength() / 2;
		ShapeSettings *one;
		if (half < r.radius * 0.05f) {
			auto *ball = new SphereShapeSettings(r.radius);
			ball->SetDensity(r.density > 0 ? r.density : density);
			one = ball;
		} else {
			auto *capsule = new CapsuleShapeSettings(half, r.radius);
			capsule->SetDensity(r.density > 0 ? r.density : density);
			// a capsule's along its y: turned to lie from a to b
			one = new RotatedTranslatedShapeSettings(Vec3::sZero(), JPH::Quat::sFromTo(Vec3::sAxisY(), vec(along / (2 * half))), capsule);
		}
		parts.push_back({ vec((r.a + r.b) / 2), one });
	}
	return compound(parts);
}

float ownMass(const std::vector<Rod> &rods)
{
	float mass = 0;
	for (const Rod &r : rods)
		if (r.density > 0)
			mass += r.density * core::PI * r.radius * r.radius * ((r.b - r.a).getLength() + 4.f / 3 * r.radius);
	return mass;
}

} // namespace physics::detail::shapes
