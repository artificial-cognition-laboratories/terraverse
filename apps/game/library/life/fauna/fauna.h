// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

/*
	Fauna: creatures' bodies from their genes (README.md,
	.agents/planning/sprint-175-faunagen-lab.md). The door: callers include
	this and nothing behind it.

	A creature is a body plan (four legs, a bird) × its genes (genes/, plan/). Its rig (rig/) is
	the bones its genes make; a Walker (gait/) poses them each frame as it
	moves over the ground, and a Flyer a bird in the air; voxel/ makes it of cubes as the world's blocks are, and
	gives a pose's faces to draw (body/: its bones as beams). Behaviour is
	not here: what moves a creature is its caller's.
*/
#include "library/life/fauna/genes/genes.h"
#include "library/life/fauna/genes/biped.h"
#include "library/life/fauna/genes/bird.h"
#include "library/life/fauna/genes/quadruped.h"
#include "library/life/fauna/plan/plan.h"
#include "library/life/fauna/rig/rig.h"
#include "library/life/fauna/rig/pose.h"
#include "library/life/fauna/gait/gait.h"
#include "library/life/fauna/gait/walker.h"
#include "library/life/fauna/gait/flyer.h"
#include "library/life/fauna/body/body.h"
#include "library/life/fauna/voxel/model.h"
