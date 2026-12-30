// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/arms/src/bloom.h"
#include <algorithm>
#include <cmath>

namespace arms::bloom {

namespace {
constexpr float MOVE = 0.45f;        // degrees each m/s across the ground adds: a walk ~2°, a run ~3°
constexpr float MOVE_MOST = 3.5f;    // degrees moving adds at most
constexpr float STILL = 0.4f;        // m/s: slower than this is standing still (a sway, a step on the spot)
constexpr float AIR = 3;             // degrees off the ground adds
constexpr float AIRBORNE = 1.5f;     // m/s up or down: past this, off the ground
constexpr float HEAT = 0.3f;         // degrees bloomed each m/s of recoil: a rifle's ~1°, a carbine's under half
constexpr float HIP[] = { 1.2f, 2.2f }; // degrees firing from the hip adds: a light gun's, a long one's (over LONG kg)
constexpr float LONG = 2;
constexpr float HEAT_MOST = 8;       // degrees shots bloom it at most
constexpr float SETTLE = 0.22f;      // s: the heat's time to fall to a third
constexpr float POSTURES[] = { 1, 0.65f, 0.45f }; // × the whole, by Posture
} // namespace

float cone(const Gun &gun, const Motion &motion, float heat)
{
	const float moving = std::clamp((motion.along - STILL) * MOVE, 0.f, MOVE_MOST);
	const float air = std::fabs(motion.up) > AIRBORNE ? AIR : 0;
	const float hip = motion.sighted ? 0 : HIP[gun.mass > LONG];
	return (gun.spread + hip + moving + air + std::min(heat, HEAT_MOST)) * POSTURES[(int)motion.posture];
}

float fired(const Gun &gun, float heat)
{
	return std::min(heat + HEAT * recoil(gun), HEAT_MOST);
}

float cooled(float heat, float dt)
{
	return heat * std::exp(-dt / SETTLE);
}

} // namespace arms::bloom
