// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/src/rigid/world.h"

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>
#include <string>

/*
	What physics' own files share of Jolt: its types to ours and back. Internal: only
	library/universe/physics's .cpp files include it.
*/
namespace physics::detail {

using namespace JPH;

inline Vec3 vec(v3f v) { return Vec3(v.X, v.Y, v.Z); }
inline RVec3 rvec(v3d v) { return RVec3(v.X, v.Y, v.Z); }
inline v3f out(Vec3 v) { return v3f(v.GetX(), v.GetY(), v.GetZ()); }
inline v3d rout(RVec3 v) { return v3d(v.GetX(), v.GetY(), v.GetZ()); }
inline JPH::Quat quat(physics::Quat q) { return JPH::Quat(q.x, q.y, q.z, q.w).Normalized(); }
inline physics::Quat qout(JPH::Quat q) { return { q.GetX(), q.GetY(), q.GetZ(), q.GetW() }; }

inline RefConst<Shape> made(ShapeSettings &s)
{
	ShapeSettings::ShapeResult r = s.Create();
	if (r.HasError())
		throw PhysicsError(std::string("physics: ") + r.GetError().c_str());
	return r.Get();
}

struct Placed
{
	RVec3 position;
	JPH::Quat rotation;
};

// a then b (b in a's frame)
inline Placed then(const Placed &a, const Relative &b)
{
	return { a.position + RVec3(a.rotation * vec(b.offset)), a.rotation * quat(b.rotation) };
}

} // namespace physics::detail
