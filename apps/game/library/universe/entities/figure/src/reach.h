// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/figure/src/skeleton.h"

/*
	An arm put where its hand's wanted (sprint 191, its own since 208): what holds a gun to the eye (aim.h) and a
	blade up to guard (guard.h). Pure.
*/
namespace figure {

// A frame from its axes.
core::matrix4 axes(v3f x, v3f y, v3f z);
// One arm's bones reaching `wrist` (the figure's frame), its fingers along `fingers`; `chest`: where the chest is.
void reach(Bones &b, int side, v3f wrist, v3f fingers, const core::matrix4 &chest);

} // namespace figure
