// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/src/rigid/jolt.h"
#include <vector>

// Shapes from boxes (sprint 144, out of world.cpp): what an assembly's bodies and the ground are made of.
namespace physics::detail::shapes {

// Boxes as one shape: Jolt's compound wants two or more.
RefConst<Shape> compound(std::vector<std::pair<Vec3, Ref<ShapeSettings>>> &parts, const JPH::Quat &turn = JPH::Quat::sIdentity());
Ref<ShapeSettings> box(const aabb3f &b, float density);
float volume(const aabb3f &b);
// Rods as one shape (sprint 156): those of no density carrying `mass` between them, by volume. Throws
// PhysicsError on a rod of no radius.
RefConst<Shape> rods(const std::vector<Rod> &rods, float mass);
// What rods weigh of their own (those with a density).
float ownMass(const std::vector<Rod> &rods);

} // namespace physics::detail::shapes
