// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/figure/src/guard.h"
#include "library/universe/entities/figure/src/reach.h"
#include <algorithm>
#include <cmath>

namespace figure {

namespace {
// Where each wrist goes from the middle of the chest's top (nodes: the body's right, up, ahead), and which way its fingers point
const v3f RIGHT_AT(0.24f, -0.1f, 0.34f), LEFT_AT(-0.16f, 0.02f, 0.36f);
const v3f RIGHT_FINGERS(-0.55f, 0.45f, 0.7f), LEFT_FINGERS(0.5f, 0.6f, 0.62f);
constexpr float FOLLOWS = 0.5f; // of the view's pitch: a blow from above is met higher
} // namespace

Bones guard(const Bones &posed, float up, float pitch)
{
	Bones raised = posed;
	const core::matrix4 chest = posed.lower.matrix() * posed.hips.matrix() * posed.chest.matrix();
	const v3f lift(0, -std::sin(pitch) * FOLLOWS * 0.4f, 0);
	const v3f top(0, CHEST_TALL * FIGURE_SCALE, 0);
	const auto to = [&](v3f at) {
		v3f out = top + at + lift;
		chest.transformVect(out);
		return out;
	};
	reach(raised, 0, to(RIGHT_AT), chest.rotateAndScaleVect(RIGHT_FINGERS).normalize(), chest);
	reach(raised, 1, to(LEFT_AT), chest.rotateAndScaleVect(LEFT_FINGERS).normalize(), chest);
	return blend(posed, raised, std::clamp(up, 0.f, 1.f));
}

} // namespace figure
