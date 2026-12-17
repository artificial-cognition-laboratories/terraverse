// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/src/flight/pilot.h"
#include "library/universe/physics/src/rigid/world.h"

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <optional>
#include <vector>

namespace JPH { class PhysicsSystem; }

namespace physics {

// An assembly flown (sprint 143): its pilot's stick and pedals to its control surfaces' hinges,
// and its engines' power to its propellers' pull. What lifts it is only its shape (aero.h).
class Flight
{
public:
	// What it refers to outlives it, as a Vehicle's does.
	struct Opts
	{
		JPH::PhysicsSystem &system;
		const std::vector<JPH::BodyID> &bodies;                 // the assembly's, its root first
		const Assembly &assembly;
		const std::vector<JPH::Ref<JPH::HingeConstraint>> &hinges; // its hinges', in the assembly's order
		const Field &field;                                      // the air where its propellers are
	};
	explicit Flight(const Opts &opts) : o(opts) {}
	// Whether an assembly has anything for a pilot to fly.
	static bool flies(const Assembly &a);

	// What its wheels are given of its pilot's: no pedals (its engines turn
	// its propellers), the nose wheel steered by the rudder and stick.
	static std::optional<Drive> wheels(const Assembly &a, const std::optional<Drive> &by);

	// A step: `by` none, it's left alone (the stick centred, the engine idle).
	void fly(const std::optional<Drive> &by, float dt);
	// What its pilot's hands and feet have it doing now.
	const Pilot::Controls &controls() const;

private:
	Opts o;
	Pilot m_pilot;
	float m_spool = 0; // how far its jets are spun up (0..1)
};

} // namespace physics
