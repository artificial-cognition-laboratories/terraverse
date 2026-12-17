// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/src/rigid/jolt.h"
#include "library/universe/physics/src/vehicles/driver.h"
#include "library/universe/physics/src/vehicles/powertrain.h"
#include "library/universe/physics/src/rigid/world.h"

#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Body/MassProperties.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <functional>
#include <optional>
#include <vector>

namespace JPH { class PhysicsSystem; }

namespace physics {

// An assembly's wheels rolling: a Jolt vehicle on its root, there as long as this is.
class Vehicle
{
public:
	// What it refers to outlives it: the assembly's freed only once it's stopped rolling.
	struct Opts
	{
		JPH::PhysicsSystem &system;
		const std::vector<JPH::BodyID> &bodies; // the assembly's, its root first
		const Assembly &assembly;
		const std::vector<float> &masses;       // each body's
		float mass;                             // all of it
		std::optional<Drive> drive;             // its driver's (none: its wheels don't steer)
		const std::function<float(const v3d &)> &surface; // the ground's say in grip (may be none)
		JPH::ObjectLayer tyre;                  // what its tyres are cast as
	};
	explicit Vehicle(const Opts &opts);
	~Vehicle();
	Vehicle(const Vehicle &) = delete;
	Vehicle &operator=(const Vehicle &) = delete;

	// Its driver's hands and feet to its wheels.
	void drive(const std::optional<Drive> &by);
	// A step: its driver's feet and hands, its engines' push, each wheel's axle friction, its body put where it is.
	void follow();
	// How far wheel `i`'s spring has it from where it was built, the root being there.
	JPH::RVec3 sprung(size_t i, const detail::Placed &root) const;

	JPH::Wheel &wheel(size_t i) const;
	JPH::RMat44 at(size_t i, JPH::Vec3 right, JPH::Vec3 up) const;
	// How fast its tyre slides over the ground along its way (m/s, + spinning ahead), and what of that it rolls at.
	struct Slide { float by, pace; };
	Slide slide(size_t i) const;
	static float inertia(const JPH::Wheel &w);

private:
	// Its pedals and steering, as its driver's come to hold them.
	void control();
	// The sine of the ground's rise along its way, from its back wheels to its front: + going up,
	// 0 with an end in the air.
	float slope() const;
	// What its tyre can hold along its way before it slides (N), by the weight on it.
	float holds(size_t i) const;
	// How many of its wheels its engines turn: none, if it has no engine.
	size_t driven() const;

	Opts o;
	// A wheel as it's steered, stopped and pushed.
	struct Corner
	{
		JPH::Ref<JPH::WheelSettingsWV> settings; // Jolt's, read by it each step
		float ahead = 0, right = 0;              // of its root's origin (nodes)
		float stops = 0;                         // N·m its brake can do
		float ground = 1;                        // the ground's say in its grip, last it touched any
	};
	std::vector<Corner> m_corners;
	JPH::Vec3 m_ahead;           // the way it goes (its root's frame)
	// As hard as it's pushed ahead and back, its engines easing off (N): well under what would lift its front, or its back.
	float m_lifts[2] = { 0, 0 };
	float m_pivot = 0;           // how far ahead the middle of its turn is: its unsteered wheels'
	std::optional<Driver> m_driver;
	std::optional<Powertrain> m_powertrain; // none: no engine, or no wheel it turns
	Drive m_keys;
	JPH::Ref<JPH::VehicleConstraint> m_vehicle;
};

// A root that carries wheels, as Jolt's told of it.
namespace wheeled {
using Shapes = std::vector<JPH::RefConst<JPH::Shape>>;
JPH::MassProperties mass(const Assembly &a, const Shapes &shapes, const std::vector<float> &masses);
JPH::RefConst<JPH::Shape> shape(const Assembly &a, const Shapes &shapes, const std::vector<float> &masses);
} // namespace wheeled

} // namespace physics
