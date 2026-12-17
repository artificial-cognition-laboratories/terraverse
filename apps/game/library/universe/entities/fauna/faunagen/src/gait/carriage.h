// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/gait/frame.h"
#include "library/universe/entities/fauna/faunagen/src/rig/pose.h"
#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"
#include <functional>
#include <memory>

namespace fauna {

// The ground's height under a place (world x, z).
using Ground = std::function<float(float x, float z)>;

// Where the body is this step, as its carriage needs it.
struct Carried
{
	float dt;
	const BodyFrame &body;
	v3f ahead, right;    // the way it faces, level
	float bob;           // m: how far its body rises and falls this step
	float froude, moved; // moved: 0 standing .. 1 well under way
	float phase, stride; // its cycle (0..1) and stride (m)
	int beats;           // its gait's rises a cycle: two when its feet fall one at a time
	const Ground &ground;
	float strike;        // 0 none, else 0..1 through a blow (a biped's arms)
};

/*
	What a body carries over its legs, posed on them each step: a plan's own
	neck, head, ears, wings and tail. The walker places the body and its
	feet the same for every plan; how a quadruped holds its head steady and
	a bird bobs its own is each plan's carriage.
*/
class Carriage
{
public:
	virtual ~Carriage() = default;
	// Its bones of `pose`, this step.
	virtual void step(const Carried &c, Pose &pose) = 0;
	// What follows the body (a tail, ears) back at rest.
	virtual void reset() = 0;
};

// The carriage of a rig's plan, posing the rig (which must outlive it).
std::unique_ptr<Carriage> carriage(const Rig &rig);

} // namespace fauna
