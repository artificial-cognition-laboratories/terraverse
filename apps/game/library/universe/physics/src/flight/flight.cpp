// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/flight/flight.h"
#include "library/universe/physics/src/rigid/jolt.h"
#include "library/universe/physics/src/flight/propeller.h"
#include "library/universe/physics/src/flight/jet.h"

#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <algorithm>

namespace physics {

using namespace detail;

bool Flight::flies(const Assembly &a)
{
	return !a.propellers.empty() || !a.jets.empty() || std::any_of(a.hinges.begin(), a.hinges.end(), [](const Hinge &h) { return h.control.has_value(); });
}

std::optional<Drive> Flight::wheels(const Assembly &a, const std::optional<Drive> &by)
{
	if (!by || !flies(a))
		return by;
	Drive d = *by;
	d.forward = 0;
	d.right = std::clamp(by->right + by->rudder, -1.f, 1.f);
	return d;
}

void Flight::fly(const std::optional<Drive> &by, float dt)
{
	const Pilot::Controls &c = m_pilot.step(by.value_or(Drive{}), dt);
	for (size_t i = 0; i < o.assembly.hinges.size(); i++)
		if (const std::optional<Control> &k = o.assembly.hinges[i].control)
			o.hinges[i]->SetTargetAngle(k->travel * m_pilot.at(k->by));
	BodyInterface &bi = o.system.GetBodyInterfaceNoLock();
	// its jets spun toward the throttle, and each pushing as it's spun
	m_spool = jet::spooled(m_spool, c.throttle, dt);
	for (const Jet &j : o.assembly.jets) {
		const BodyID id = o.bodies[j.body];
		BodyLockRead lock(o.system.GetBodyLockInterfaceNoLock(), id);
		const JPH::Body &body = lock.GetBody();
		const RMat44 frame = body.GetWorldTransform();
		const RVec3 nozzle = frame * vec(j.at);
		const Vec3 axis = frame.GetRotation().Multiply3x3(vec(j.axis)).Normalized();
		const float air = o.field(rout(nozzle), out(body.GetPointVelocity(nozzle))).air;
		const float push = jet::thrust(j.thrust, m_spool, air);
		lock.ReleaseLock();
		if (push > 0)
			bi.AddForce(id, axis * push, nozzle, EActivation::Activate);
	}
	if (o.assembly.propellers.empty() || c.throttle <= 0)
		return;
	// the engines' power shared between its propellers
	const float power = o.assembly.power * c.throttle / o.assembly.propellers.size();
	for (const Propeller &p : o.assembly.propellers) {
		const BodyID id = o.bodies[p.body];
		BodyLockRead lock(o.system.GetBodyLockInterfaceNoLock(), id);
		const JPH::Body &body = lock.GetBody();
		const RMat44 frame = body.GetWorldTransform();
		const RVec3 hub = frame * vec(p.at);
		const Vec3 axis = frame.GetRotation().Multiply3x3(vec(p.axis)).Normalized();
		const Vec3 v = body.GetPointVelocity(hub);
		const float air = o.field(rout(hub), out(v)).air;
		const float pull = thrust(power, v.Dot(axis), air, p.radius);
		lock.ReleaseLock();
		// (an engine running wakes what's gone to sleep standing: sprint 143, a plane left a
		// while didn't answer its throttle on the server, while its driver's client did)
		bi.AddForce(id, axis * pull, hub, EActivation::Activate);
	}
}

const Pilot::Controls &Flight::controls() const
{
	return m_pilot.controls();
}

} // namespace physics
