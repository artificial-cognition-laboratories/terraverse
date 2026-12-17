// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/gait/carriage.h"
#include "library/universe/entities/fauna/faunagen/src/rig/pose.h"
#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"
#include <memory>

namespace fauna {

// What its wings are doing.
enum class Flying : uint8_t
{
	Flap,  // beating: climbing, slow, speeding up
	Glide, // held out: fast enough, or coming down
	Flare, // braking to land: body up, wings beating forward, legs out
};
const char *flyingId(Flying f);

/*
	A bird in the air, posed each frame: the walker's counterpart. It decides
	nothing about where the bird goes: its caller flies it and says where its
	hips are and how it's moving. From that it beats its wings as hard as
	the motion needs (climbing, slow, speeding up), at a rate its size sets,
	or holds them out to glide, swept back the faster it goes; banks into a
	turn; flares to land; and its legs push off the ground, tuck up behind,
	and reach down again as the ground comes near.
*/
class Flyer
{
public:
	struct Opts
	{
		const Rig &rig; // must outlive it (a rig with wings)
	};
	explicit Flyer(Opts opts);

	struct Step
	{
		float dt;
		v3f at;        // its hips, in the world
		float heading; // radians: 0 faces +z, a quarter turn +x
		v3f velocity;  // m/s
		const Ground &ground;
	};
	// The bones this frame, in the world.
	const Pose &step(const Step &s);
	void reset();

	struct Readout
	{
		Flying flying;
		float beat;  // wingbeats a second
		float power; // 0 gliding .. 1 beating as hard as it can
		float bank;  // radians, its right wing down
		float speed;
	};
	Readout readout() const { return m_readout; }

	// The speed it glides at, m/s: slower than this it must beat its wings.
	static float glide(const Rig &rig);
	// The wingbeats a second of a bird this heavy (kg): a finch's a blur, a heron's slow.
	static float beat(float kg);

private:
	const Rig &m_rig;
	std::unique_ptr<Carriage> m_carriage;
	Pose m_pose;
	bool m_fresh = true;
	float m_phase = 0, m_power = 0, m_bank = 0, m_tuck = 0, m_accel = 0, m_speed = 0, m_heading = 0;
	Readout m_readout{};
};

} // namespace fauna
