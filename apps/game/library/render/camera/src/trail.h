// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <optional>

namespace camera {

// A subject's place as a camera follows it: behind by `lag` s, so a hop or a turn is never a jerk.
class Trail
{
public:
	explicit Trail(float lag) : m_lag(lag) {}
	// The subject's at `at`, `dt` s since the last: where the camera takes it to be
	v3f step(const v3f &at, float dt);

private:
	float m_lag;
	std::optional<v3f> m_at;
	v3f m_speed = v3f(0);
};

} // namespace camera
