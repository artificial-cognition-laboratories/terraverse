// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/rigid/hinges.h"
#include <cmath>

namespace physics::detail {
namespace {

// a control surface's motor: quick and well damped, and stronger than the
// air on any surface a pilot could hold
constexpr float HOLDS_HZ = 20, DAMPED = 1, MOST_TORQUE = 50000; // N·m

} // namespace

Ref<HingeConstraint> hingeOf(BodyInterface &bodies, const Hinge &h, const Placed &at, BodyID a, BodyID b)
{
	HingeConstraintSettings s;
	s.mSpace = EConstraintSpace::WorldSpace;
	const Vec3 axis = (at.rotation * vec(h.axis)).Normalized();
	s.mPoint1 = s.mPoint2 = at.position + RVec3(at.rotation * vec(h.anchor));
	s.mHingeAxis1 = s.mHingeAxis2 = axis;
	s.mNormalAxis1 = s.mNormalAxis2 = axis.GetNormalizedPerpendicular();
	s.mMaxFrictionTorque = h.friction;
	float limit = h.limit;
	if (h.control) {
		// it goes as far as it's sent and a little more, no further
		limit = std::abs(h.control->travel) * 1.1f;
		s.mMotorSettings = MotorSettings(HOLDS_HZ, DAMPED, MOST_TORQUE, MOST_TORQUE);
	}
	if (limit > 0) {
		s.mLimitsMin = -limit;
		s.mLimitsMax = limit;
	}
	Ref<HingeConstraint> c = StaticCast<HingeConstraint>(Ref<Constraint>(bodies.CreateConstraint(&s, a, b)));
	if (h.control) {
		c->SetMotorState(EMotorState::Position);
		c->SetTargetAngle(0);
	}
	return c;
}

Ref<HingeConstraint> pinOf(BodyInterface &bodies, const Pin &p, BodyID body)
{
	HingeConstraintSettings s;
	s.mSpace = EConstraintSpace::WorldSpace;
	const Vec3 axis = vec(p.axis).Normalized();
	s.mPoint1 = s.mPoint2 = rvec(p.anchor);
	s.mHingeAxis1 = s.mHingeAxis2 = axis;
	s.mNormalAxis1 = s.mNormalAxis2 = axis.GetNormalizedPerpendicular();
	// (an invalid body is the world, fixed)
	return StaticCast<HingeConstraint>(Ref<Constraint>(bodies.CreateConstraint(&s, BodyID(), body)));
}

} // namespace physics::detail
