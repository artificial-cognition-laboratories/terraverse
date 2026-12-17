// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/gait/carriage.h"
#include "library/universe/entities/fauna/faunagen/src/gait/gait.h"
#include "library/universe/entities/fauna/faunagen/src/rig/pose.h"
#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace fauna {

/*
	A body moving over the ground on its legs (four, or a bird's two), posed
	each frame. It decides nothing about where the body goes: its caller
	moves it (the physics, a lab's treadmill) and says where it is and how
	fast. From that it chooses a gait, plants feet that stay planted, swings
	the others to where they'll land, bobs and pitches the body; what the
	body carries (a head held steady, a bird's bobbing, a tail, ears, folded
	wings) is its plan's carriage. Pure: what a lab draws and what the game
	draws are the same answer.
*/
class Walker
{
public:
	// The ground's height under a place (world x, z).
	using Ground = fauna::Ground;

	struct Opts
	{
		const Rig &rig; // must outlive it
	};
	explicit Walker(Opts opts);

	struct Step
	{
		float dt;
		v3f at;        // the body's middle, on the ground (its y is not read)
		float heading; // radians: 0 faces +z, a quarter turn +x
		v3f velocity;  // m/s, the body's
		const Ground &ground;
		float strike = 0; // 0 none, else 0..1 through a blow: what its arms do (a biped's)
	};
	// The bones this frame, in the world. The first step after reset() stands at rest.
	const Pose &step(const Step &s);
	void reset();

	struct Readout
	{
		Gait gait;
		float speed, froude;
		float stride, cadence; // m, cycles/s
		std::vector<bool> down; // each leg's foot, in its rig's order
	};
	Readout readout() const;

private:
	struct Footing
	{
		bool down = true;
		v3f at;       // its ankle, in the world
		v3f from;     // where its swing began
		v3f facing;   // the way its paw points while it's down
		float t = 0, length = 0; // into its swing, and how long it swings for (s)
		float down_for = 0;      // s
	};

	// One end of the body (its hips, its shoulders): the legs under it and where it is at rest
	struct End
	{
		std::vector<size_t> legs; // none for a bird's front: it stays level ahead of its hips
		int left = -1, right = -1; // a leg each side (none for a bird's front)
		float z, y, rest;         // body frame; its legs' standing height
	};

	const Rig &m_rig;
	End m_hind, m_front;
	std::unique_ptr<Carriage> m_carriage;
	bool m_fresh = true;
	Gait m_gait, m_was;
	float m_blend = 1;  // from the last gait to this one, 0..1
	std::array<float, 4> m_offset;
	float m_duty;
	float m_phase = 0;
	float m_hind_y = 0, m_front_y = 0; // the hips' and shoulders' heights, eased
	float m_heading = 0;
	float m_sway = 0;                  // m: the body shifted toward its right, over the feet holding it up
	float m_roll_hind = 0, m_roll_front = 0;
	std::vector<Footing> m_feet;
	Pose m_pose;
	Readout m_readout{};
};

} // namespace fauna
