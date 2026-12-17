// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/flight/air.h"

#include <cmath>

namespace physics::detail::air {

std::vector<Push> on(const JPH::Body &body, const Aero &aero, const std::vector<Bend> &bends, float q)
{
	std::vector<Push> out;
	const RMat44 frame = body.GetWorldTransform();
	const Mat44 turn = frame.GetRotation();
	// how near the speed of sound it goes
	const float mach = body.GetLinearVelocity().Length() / SOUND;
	const float rise = bluntRise(mach);
	// its drag each way along each axis, at the middle of what shows that way
	for (int axis = 0; axis < 3; axis++) {
		const RVec3 p = frame * vec(aero.centre[axis]);
		const Vec3 d = turn.GetColumn3(axis);
		const float along = body.GetPointVelocity(p).Dot(d);
		if (along != 0)
			out.push_back({ d * (-q * rise * aero.drags[axis][along > 0 ? 0 : 1] * std::abs(along) * along), p });
	}
	for (size_t i = 0; i < aero.surfaces.size(); i++) {
		const Bend bend = bends.empty() ? Bend{} : bends[i];
		if (!bend.flown)
			continue;
		Surface s = aero.surfaces[i];
		s.incidence += bend.incidence;
		const RVec3 p = frame * vec(s.at);
		const Vec3 n = turn.Multiply3x3(vec(s.normal)), c = turn.Multiply3x3(vec(s.chord));
		const Vec3 at = body.GetPointVelocity(p);
		// the flow across its span
		const float vc = at.Dot(c), vn = at.Dot(n);
		const float vv = vc * vc + vn * vn;
		if (vv < 0.01f)
			continue;
		// the sweep it meets the air at: its own, more or less as the air comes from aside (sprint 144)
		const float swept = sweepOf(s, detail::out(turn.Transposed3x3().Multiply3x3(at)));
		const Coefficients k = coefficients(s, std::atan2(-vn, vc), swept, mach);
		const Vec3 along = (c * vc + n * vn) / std::sqrt(vv);
		const Vec3 up = (n - along * vn / std::sqrt(vv)).NormalizedOr(n);
		out.push_back({ (up * k.lift - along * k.drag) * (q * vv * (s.area + bend.area)), p });
	}
	return out;
}

} // namespace physics::detail::air
