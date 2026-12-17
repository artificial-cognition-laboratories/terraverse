// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/vehicles/vehicle.h"

#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <algorithm>
#include <cmath>
#include <map>

namespace physics {

using namespace detail;

namespace {

// a tyre's grip at its best, and sliding: along its way, and sideways
constexpr float PEAK = 1.2f, SPUN = 1.0f, DRIFTING = 1.1f;

// A gearbox that suits it: the first gear pulls about half its weight, or reaches 40 km/h if it's stronger.
std::vector<float> geared(float power, float mass)
{
	const float first = std::clamp(power / (0.8f * 0.5f * mass * 9.81f), 1.5f, 11.f);
	return { first, first * 1.7f, first * 2.7f, first * 4 };
}

// A wheel's suspension about where it's built (its travel and sag are
// its own: sprint 75). It droops by its sag, or half its travel if
// that's less, and rises the rest of its travel; Jolt's spring pushes
// nothing at full droop, so it's preloaded by the sag that's left: at
// rest it sits where it was built (sprint 76: a soft long spring rode
// high)
float droop(const Wheel &w) { return std::min(w.sag, w.travel / 2); }
float rise(const Wheel &w) { return w.travel - droop(w); }
// its backstop is short of its tyre by all it rises and a little
float backstop(const Wheel &w) { return rise(w) + 0.02f; }

} // namespace

Vehicle::Vehicle(const Opts &opts) : o(opts)
{
	const Vec3 up(0, 1, 0), axis = vec(o.assembly.wheels[0].axis);
	VehicleConstraintSettings v;
	v.mUp = up;
	// forward is along the wheels' rolling line the way its seat faces
	// (sprint 73)
	const Vec3 rolling = up.Cross(axis).Normalized();
	v.mForward = rolling.Dot(vec(o.assembly.facing)) >= 0 ? rolling : -rolling;
	WheeledVehicleControllerSettings *controller = new WheeledVehicleControllerSettings();
	v.mController = controller;
	// along its rolling line, where each wheel is
	const auto along = [&](const Wheel &w) { return vec(w.centre).Dot(v.mForward); };
	for (const Wheel &w : o.assembly.wheels) {
		WheelSettingsWV *s = new WheelSettingsWV();
		// at rest where it was built, the spring sagged
		s->mPosition = vec(w.centre) + up * rise(w);
		s->mSuspensionDirection = -up;
		s->mSuspensionMinLength = 0;
		s->mSuspensionMaxLength = w.travel;
		s->mSuspensionPreloadLength = w.sag - droop(w);
		s->mSuspensionForcePoint = vec(w.centre);
		s->mWheelUp = s->mSteeringAxis = up;
		s->mWheelForward = v.mForward;
		s->mRadius = w.radius;
		s->mWidth = 2 * w.half_width;
		s->mInertia = o.masses[w.body] * w.radius * w.radius / 2;
		// its axle's friction is follow()'s: Jolt's brakes lock a wheel
		// that's stopped for good
		s->mAngularDamping = 0;
		// steered and braked by control(), each step
		s->mMaxSteerAngle = s->mMaxBrakeTorque = 0;
		s->mMaxHandBrakeTorque = w.steers ? 0 : 2 * o.mass * 9.81f * w.radius; // (enough to lock it)
		// its tread's grip (sprint 74). Jolt takes the root of it with the ground's, so a tread that
		// grips more than most gains by its square along its way; sideways by less, so a hard turn
		// slides before it tips (sprint 142). Little's lost sideways once it's sliding.
		const float grip = w.grip / Wheel::GRIP;
		s->mLongitudinalFriction.Clear();
		s->mLateralFriction.Clear();
		for (const auto &[at, much] : { std::pair(0.f, 0.f), std::pair(0.06f, PEAK), std::pair(0.2f, SPUN) })
			s->mLongitudinalFriction.AddPoint(at, much * grip * grip);
		for (const auto &[at, much] : { std::pair(0.f, 0.f), std::pair(3.f, PEAK), std::pair(20.f, DRIFTING) })
			s->mLateralFriction.AddPoint(at, much * std::pow(grip, 1.3f));
		m_corners.push_back({ s, along(w), vec(w.centre).Dot(up.Cross(v.mForward)), o.mass * 9.81f * w.radius, 1 });
		v.mWheels.push_back(s);
	}
	m_ahead = v.mForward;
	{
		float front = -INFINITY, back = INFINITY, fixed = 0, all = 0;
		size_t unsteered = 0;
		for (size_t i = 0; i < m_corners.size(); i++) {
			const float at = m_corners[i].ahead;
			front = std::max(front, at);
			back = std::min(back, at);
			all += at / m_corners.size();
			if (!o.assembly.wheels[i].steers) {
				fixed += at;
				unsteered++;
			}
		}
		m_pivot = unsteered ? fixed / unsteered : all;
		m_driver.emplace(Driver::Opts{ std::max(front - back, 0.5f) });
	}
	// each spring as stiff as its sag under its share of the weight
	// (ω² = g / sag), damped short of bouncing
	for (size_t i = 0; i < v.mWheels.size(); i++) {
		const float hz = std::sqrt(9.81f / o.assembly.wheels[i].sag) / (2 * JPH_PI);
		v.mWheels[i]->mSuspensionSpring = SpringSettings(ESpringMode::FrequencyAndDamping, hz, 0.7f);
	}
	{
		BodyLockWrite lock(o.system.GetBodyLockInterfaceNoLock(), o.bodies[0]);
		m_vehicle = new VehicleConstraint(lock.GetBody(), v);
	}
	if (driven() > 0) {
		// a push at the ground lifts the end it goes toward once it's the weight × (how far the middle
		// of its mass is from the wheels it'd tip over) / (how high that is)
		constexpr float SHARE = 0.8f; // of that: its springs let it squat, and the mass is higher and further back then
		const Vec3 mass = m_vehicle->GetVehicleBody()->GetShape()->GetCenterOfMass();
		float low = INFINITY, front = -INFINITY, back = INFINITY;
		for (size_t i = 0; i < m_corners.size(); i++) {
			const Wheel &w = o.assembly.wheels[i];
			low = std::min(low, w.centre.Y - w.radius);
			front = std::max(front, m_corners[i].ahead);
			back = std::min(back, m_corners[i].ahead);
		}
		const float at = mass.Dot(m_ahead), high = std::max(0.1f, mass.GetY() - low);
		const float least = 0.2f * o.mass * 9.81f; // (a one-axle thing has no end to lift)
		m_lifts[0] = std::max(least, SHARE * o.mass * 9.81f * (at - back) / high);
		m_lifts[1] = std::max(least, SHARE * o.mass * 9.81f * (front - at) / high);
		m_powertrain.emplace(Powertrain::Opts{ o.assembly.power, o.assembly.gears.empty() ? geared(o.assembly.power, o.mass) : o.assembly.gears });
	}
	m_vehicle->SetVehicleCollisionTester(new VehicleCollisionTesterCastCylinder(o.tyre));
	if (o.surface) {
		VehicleConstraint *vehicle = m_vehicle;
		const std::function<float(const v3d &)> &surface = o.surface;
		m_vehicle->SetCombineFriction([this, vehicle, &surface](uint wheel, float &longitudinal, float &lateral, const JPH::Body &body, const SubShapeID &) {
			const RVec3 at = vehicle->GetWheel(wheel)->GetContactPosition();
			const float here = surface(v3d(at.GetX(), at.GetY() - 0.05, at.GetZ()));
			// (Jolt's own combining, then the ground's say)
			m_corners[wheel].ground = here;
			longitudinal = sqrt(longitudinal * body.GetFriction()) * here;
			lateral = sqrt(lateral * body.GetFriction()) * here;
		});
	}
	o.system.AddConstraint(m_vehicle);
	o.system.AddStepListener(m_vehicle);
	drive(o.drive);
}

Vehicle::~Vehicle()
{
	o.system.RemoveStepListener(m_vehicle);
	o.system.RemoveConstraint(m_vehicle);
}

void Vehicle::drive(const std::optional<Drive> &by)
{
	m_keys = by.value_or(Drive{});
	o.drive = by;
	if (m_keys.forward != 0 || m_keys.right != 0 || m_keys.brake != 0)
		o.system.GetBodyInterfaceNoLock().ActivateBody(o.bodies[0]);
}

void Vehicle::control()
{
	const JPH::Body &root = *m_vehicle->GetVehicleBody();
	const float pace = root.GetLinearVelocity().Dot(root.GetRotation() * m_ahead);
	Drive keys = m_keys;
	if (!m_powertrain)
		keys.forward = 0;
	const Driver::Controls now = m_driver->step(keys, pace, (float)STEP);
	const bool held = o.drive && m_powertrain; // a cart, or with nobody in it, rolls
	// steering: each wheel square to the one middle they all turn about, so the inner turns tighter
	float far = 0;
	for (size_t i = 0; i < m_corners.size(); i++)
		if (o.assembly.wheels[i].steers)
			far = std::max(far, std::fabs(m_corners[i].ahead - m_pivot));
	const float round = far > 0.05f ? std::tan(now.steer) / far : 0; // 1 / the turn's radius, + right
	float rim = 0;
	for (size_t i = 0; i < m_corners.size(); i++) {
		Corner &c = m_corners[i];
		const Wheel &w = o.assembly.wheels[i];
		const float off = c.ahead - m_pivot;
		const float angle = far > 0.05f ? std::atan(off * round / std::max(0.3f, 1 - c.right * round)) : now.steer;
		// Jolt steers right-handed; the world's left-handed (its x is east, z north): its left is the driver's right
		c.settings->mMaxSteerAngle = o.drive && w.steers ? angle : 0;
		// braked as hard as its tyre holds, no harder: it doesn't lock
		c.settings->mMaxBrakeTorque = std::min(c.stops, 0.75f * holds(i) * w.radius);
		if (w.driven)
			rim += wheel(i).GetAngularVelocity() * w.radius / driven();
	}
	static_cast<WheeledVehicleController *>(m_vehicle->GetController())
			->SetDriverInput(0, -1, held ? now.brake : 0, now.handbrake);
	if (!m_powertrain || !o.drive)
		return;
	if (m_keys.forward != 0)
		o.system.GetBodyInterfaceNoLock().ResetSleepTimer(o.bodies[0]);
	float push = m_powertrain->step(now.throttle, rim, (float)STEP);
	// What lifts an end is pushing harder than the slope holds it back: climbing steadily
	// lifts nothing. So on a slope the most it's pushed is gravity's pull down it, and the
	// flat's most on top, less as the slope leans its weight off its wheels (a buggy that
	// could have topped 30° was held to under half its weight).
	const float rise = slope(); // sine of its way up the ground
	const float level = std::sqrt(std::max(0.f, 1 - rise * rise)), weight = o.mass * 9.81f;
	push = std::clamp(push, -(m_lifts[1] * level + weight * std::max(0.f, -rise)),
			m_lifts[0] * level + weight * std::max(0.f, rise)) / driven();
	// shared as an open differential on each axle shares it: the same to each wheel, as much as
	// the one of its axle that holds least can take (one in the air's left out). Each axle its
	// own, so a light front climbing never holds back the back; open, so a turn's unloaded
	// inner wheels keep it from being pushed round (shared all round, a strong one spun)
	if (now.handbrake > 0)
		return;
	std::vector<float> most(m_corners.size(), 0.f);
	for (size_t i = 0; i < m_corners.size(); i++) {
		if (!o.assembly.wheels[i].driven)
			continue;
		// eased off as its tyre begins to slide the way it's pushed, and never past what its grip
		// has left after holding the turn (a tyre cornering hard has little to push with)
		constexpr float CREEP = 0.3f; // m/s: at a crawl a share of its pace is nothing
		const Slide s = slide(i);
		const float let = std::max(CREEP, o.assembly.slip * std::fabs(s.pace));
		const float turning = std::fabs(wheel(i).GetLateralLambda()) / (float)STEP, grip = holds(i);
		most[i] = std::sqrt(std::max(0.f, grip * grip - turning * turning));
		most[i] *= (0.85f + o.assembly.slip) * std::clamp(2 - s.by * std::copysign(1.f, push) / let, 0.f, 1.f);
	}
	for (size_t i = 0; i < m_corners.size(); i++) {
		if (!o.assembly.wheels[i].driven)
			continue;
		float axle = most[i]; // the least of its axle's on the ground
		for (size_t k = 0; k < m_corners.size(); k++)
			if (o.assembly.wheels[k].driven && std::fabs(m_corners[k].ahead - m_corners[i].ahead) < 0.1f &&
					m_vehicle->GetWheel((uint)k)->HasContact())
				axle = std::min(axle, most[k]);
		wheel(i).SetAngularVelocity(wheel(i).GetAngularVelocity() +
				std::clamp(push, -axle, axle) * o.assembly.wheels[i].radius * (float)STEP / inertia(wheel(i)));
	}
}

float Vehicle::slope() const
{
	// the ground's, between where its front and back wheels touch it: not the body's pitch,
	// which its springs dip under braking, nor the contacts' normals, which tip with a tyre
	// sliding sideways in a hard turn
	RVec3 ends[2] = { RVec3::sZero(), RVec3::sZero() };
	int touching[2] = { 0, 0 };
	float middle = 0;
	for (const Corner &c : m_corners)
		middle += c.ahead / m_corners.size();
	for (size_t i = 0; i < m_corners.size(); i++) {
		const JPH::Wheel &w = *m_vehicle->GetWheel((uint)i);
		if (!w.HasContact())
			continue;
		const int end = m_corners[i].ahead >= middle ? 0 : 1;
		ends[end] += w.GetContactPosition();
		touching[end]++;
	}
	if (!touching[0] || !touching[1])
		return 0; // an end in the air: nothing to say
	const Vec3 along(ends[0] / touching[0] - ends[1] / touching[1]);
	return along.LengthSq() < 1e-6f ? 0 : along.Normalized().Dot(m_vehicle->GetWorldUp());
}

float Vehicle::holds(size_t i) const
{
	const JPH::Wheel &w = *m_vehicle->GetWheel((uint)i);
	if (!w.HasContact())
		return 0;
	const float grip = o.assembly.wheels[i].grip / Wheel::GRIP;
	constexpr float GROUND = 0.7f; // the ground's bodies' friction (World)
	return std::sqrt(PEAK * grip * grip * GROUND) * m_corners[i].ground * w.GetSuspensionLambda() / (float)STEP;
}

void Vehicle::follow()
{
	control();
	for (size_t i = 0; i < o.assembly.wheels.size(); i++) {
		const Wheel &w = o.assembly.wheels[i];
		JPH::Wheel &turning = wheel(i);
		const float spin = turning.GetAngularVelocity();
		const float less = w.friction * (float)STEP / inertia(turning);
		turning.SetAngularVelocity(std::fabs(spin) <= less ? 0.f : spin - std::copysign(less, spin));
		const RMat44 to = at(i, vec(w.axis), Vec3(0, 1, 0)) * Mat44::sTranslation(-vec(w.centre));
		o.system.GetBodyInterfaceNoLock().MoveKinematic(o.bodies[w.body], to.GetTranslation(), to.GetQuaternion(), (float)STEP);
	}
}

RVec3 Vehicle::sprung(size_t i, const Placed &root) const
{
	const Wheel &w = o.assembly.wheels[i];
	const RMat44 now = at(i, vec(w.axis), Vec3(0, 1, 0));
	return RVec3(Vec3(now.GetTranslation() - (root.position + RVec3(root.rotation * vec(w.centre)))));
}

JPH::Wheel &Vehicle::wheel(size_t i) const
{
	return *m_vehicle->GetWheel((uint)i);
}

RMat44 Vehicle::at(size_t i, Vec3 right, Vec3 up) const
{
	return m_vehicle->GetWheelWorldTransform((uint)i, right, up);
}

Vehicle::Slide Vehicle::slide(size_t i) const
{
	const JPH::Wheel &w = *m_vehicle->GetWheel((uint)i);
	if (!w.HasContact())
		return { 0, 0 };
	const Vec3 over = m_vehicle->GetVehicleBody()->GetPointVelocity(w.GetContactPosition()) - w.GetContactPointVelocity();
	const float pace = over.Dot(w.GetContactLongitudinal());
	return { w.GetAngularVelocity() * w.GetSettings()->mRadius - pace, pace };
}

float Vehicle::inertia(const JPH::Wheel &w)
{
	return static_cast<const WheelSettingsWV *>(w.GetSettings())->mInertia;
}

size_t Vehicle::driven() const
{
	if (o.assembly.power <= 0)
		return 0;
	return std::count_if(o.assembly.wheels.begin(), o.assembly.wheels.end(), [](const Wheel &w) { return w.driven; });
}

namespace wheeled {

// Its root as it weighs with its wheels on (they're kinematic: their
// weight is the root's to carry), its centre of mass where all of
// theirs is: a cart with heavy wheels sits low.
MassProperties mass(const Assembly &a, const Shapes &shapes, const std::vector<float> &masses)
{
	const Shape &root = *shapes[0];
	float total = masses[0];
	Vec3 centre = root.GetCenterOfMass() * total;
	for (const Wheel &w : a.wheels) {
		total += masses[w.body];
		centre += vec(w.centre) * masses[w.body];
	}
	for (const Hub &h : a.hubs) {
		total += masses[h.body];
		centre += shapes[h.body]->GetCenterOfMass() * masses[h.body];
	}
	centre /= total;
	MassProperties all = root.GetMassProperties();
	all.Translate(root.GetCenterOfMass() - centre);
	for (const Wheel &w : a.wheels) {
		// a solid cylinder about its axle (y), then turned onto it
		const float m = masses[w.body], rr = w.radius * w.radius, ww = 4 * w.half_width * w.half_width;
		MassProperties one;
		one.mMass = m;
		one.mInertia = Mat44::sScale(Vec3(m * (3 * rr + ww) / 12, m * rr / 2, m * (3 * rr + ww) / 12));
		one.Rotate(Mat44::sRotation(JPH::Quat::sFromTo(Vec3::sAxisY(), vec(w.axis))));
		one.Translate(vec(w.centre) - centre);
		all.mMass += one.mMass;
		for (int c = 0; c < 3; c++)
			all.mInertia.SetColumn4(c, all.mInertia.GetColumn4(c) + one.mInertia.GetColumn4(c));
	}
	for (const Hub &h : a.hubs) { // a lump where it is
		MassProperties one;
		one.mMass = masses[h.body];
		one.mInertia = Mat44::sScale(Vec3::sReplicate(0));
		one.Translate(shapes[h.body]->GetCenterOfMass() - centre);
		all.mMass += one.mMass;
		for (int c = 0; c < 3; c++)
			all.mInertia.SetColumn4(c, all.mInertia.GetColumn4(c) + one.mInertia.GetColumn4(c));
	}
	all.mInertia.SetColumn4(3, Vec4(0, 0, 0, 1));
	return all;
}

// The root's shape with each wheel's backstop in it, its centre of
// mass moved to where its wheels' and its together is. A wheel's tyre
// is cast for the ground and its body never meets it; tipped on its
// side, or put down with a wheel in the ground, nothing would hold it
// up. The backstop is the wheel short of its suspension's travel: it
// only touches what the tyre's let past (sprint 67).
RefConst<Shape> shape(const Assembly &a, const Shapes &shapes, const std::vector<float> &masses)
{
	const Shape &root = *shapes[0];
	float total = masses[0];
	Vec3 centre = root.GetCenterOfMass() * total;
	StaticCompoundShapeSettings all;
	all.AddShape(Vec3::sZero(), JPH::Quat::sIdentity(), shapes[0]);
	for (const Hub &h : a.hubs) {
		total += masses[h.body];
		centre += shapes[h.body]->GetCenterOfMass() * masses[h.body];
	}
	for (const Wheel &w : a.wheels) {
		total += masses[w.body];
		centre += vec(w.centre) * masses[w.body];
		const float radius = std::max(w.radius / 2, w.radius - backstop(w));
		all.AddShape(vec(w.centre), JPH::Quat::sFromTo(Vec3::sAxisY(), vec(w.axis)),
				new CylinderShape(w.half_width, radius, std::min(0.02f, w.half_width * 0.5f)));
	}
	const RefConst<Shape> with = made(all);
	OffsetCenterOfMassShapeSettings s(centre / total - with->GetCenterOfMass(), with);
	return made(s);
}

} // namespace wheeled

} // namespace physics
