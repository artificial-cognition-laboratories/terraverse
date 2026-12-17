// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/gait/gait.h"
#include <cmath>

namespace fauna {

namespace {
// Offsets are in a rig's legs' order: a quadruped's left front, right front, left hind, right hind (its cycle
// starts when the left hind lands); a bird's left, right.
// clang-format off
constexpr std::array<GaitRow, GAITS> GAIT_ROWS = {{
	//  id        offset (LF, RF, LH, RH)          duty   froude bob    beats rock   lift   flex   yaw    roll
	{ "walk",   { 0.25f, 0.75f, 0.0f, 0.5f },    0.65f, 0.0f,  0.012f, 2,   0.0f,  0.08f, 0.0f,  0.07f, 0.05f },
	{ "trot",   { 0.5f,  0.0f,  0.0f, 0.5f },    0.45f, 0.5f,  0.03f,  2,   0.0f,  0.14f, 0.01f, 0.05f, 0.04f },
	{ "canter", { 0.3f,  0.6f,  0.0f, 0.3f },    0.4f,  2.0f,  0.04f,  1,   0.06f, 0.16f, 0.04f, 0.03f, 0.03f },
	{ "gallop", { 0.5f,  0.6f,  0.0f, 0.1f },    0.3f,  3.5f,  0.04f,  1,   0.05f, 0.2f,  0.08f, 0.02f, 0.02f },
	//            (L, R)
	{ "run",    { 0.0f,  0.5f,  0.0f, 0.0f },    0.38f, 0.5f,  0.04f,  2,   0.0f,  0.18f, 0.0f,  0.0f,  0.08f },
	{ "hop",    { 0.0f,  0.0f,  0.0f, 0.0f },    0.35f, 0.0f,  0.12f,  1,   0.1f,  0.3f,  0.0f,  0.0f,  0.0f },
}};
// clang-format on

// How far past a threshold a change up waits, and how far under a change down
constexpr float HYSTERESIS = 0.12f;
} // namespace

const GaitRow &gaitRow(Gait g)
{
	return GAIT_ROWS[size_t(g)];
}

namespace gait {

float froude(float speed, float hip)
{
	return speed * speed / (GRAVITY * hip);
}

float speed(float froude, float hip)
{
	return std::sqrt(froude * GRAVITY * hip);
}

Gait choose(float froude, Gait now, const std::vector<Gait> &gaits)
{
	size_t g = 0; // where `now` is in the rig's list (its first if it isn't one)
	while (g < gaits.size() && gaits[g] != now)
		g++;
	if (g == gaits.size())
		g = 0;
	while (g + 1 < gaits.size() && froude > gaitRow(gaits[g + 1]).froude * (1 + HYSTERESIS))
		g++;
	while (g > 0 && froude < gaitRow(gaits[g]).froude * (1 - HYSTERESIS))
		g--;
	return gaits[g];
}

float stride(float froude, float hip)
{
	return hip * 2.3f * std::pow(std::max(froude, 1e-4f), 0.3f);
}

float top(const Rig &rig)
{
	return speed(rig.top_froude, rig.hip);
}

} // namespace gait

} // namespace fauna
