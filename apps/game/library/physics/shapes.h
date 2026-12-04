// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/physics/jolt.h"
#include <vector>

// Shapes from boxes (sprint 144, out of world.cpp): what an assembly's bodies and the ground are made of.
namespace physics::detail::shapes {

// Boxes as one shape: Jolt's compound wants two or more.
RefConst<Shape> compound(std::vector<std::pair<Vec3, Ref<ShapeSettings>>> &parts, const JPH::Quat &turn = JPH::Quat::sIdentity());
Ref<ShapeSettings> box(const aabb3f &b, float density);
float volume(const aabb3f &b);

} // namespace physics::detail::shapes
