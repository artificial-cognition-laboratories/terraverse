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
#include "library/universe/entities/fauna/faunagen/src/genes/genes.h"
#include "library/universe/entities/fauna/faunagen/src/genes/biped.h"
#include "library/universe/entities/fauna/faunagen/src/genes/bird.h"
#include "library/universe/entities/fauna/faunagen/src/genes/quadruped.h"
#include "library/universe/entities/fauna/faunagen/src/plan/plan.h"
#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"
#include "library/universe/entities/fauna/faunagen/src/rig/pose.h"
#include "library/universe/entities/fauna/faunagen/src/gait/gait.h"
#include "library/universe/entities/fauna/faunagen/src/gait/walker.h"
#include "library/universe/entities/fauna/faunagen/src/gait/flyer.h"
#include "library/universe/entities/fauna/faunagen/src/body/body.h"
#include "library/universe/entities/fauna/faunagen/src/voxel/model.h"
