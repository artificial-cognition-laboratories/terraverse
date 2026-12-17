// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/gait/reach.h"
#include <algorithm>
#include <cmath>

namespace fauna::reach {

namespace {
// The hock, for a cannon held along `cannon`, unless that leaves it further from the top than the
// upper bones reach (or nearer than they fold, `least`): then the cannon leans toward the leg's
// own line (`along`), or away from it, until it isn't.
// (Along that line it always is, for an ankle within the whole leg's reach.)
v3f reachable(v3f top, v3f ankle, v3f along, v3f cannon, float meta, float upper, float least);
} // namespace

v3f twoBones(v3f root, v3f end, float first, float second, v3f bend)
{
	v3f to = end - root;
	const float far = to.getLength();
	const v3f dir = far > 1e-6f ? to / far : v3f(0, -1, 0);
	// the bend, square to the line between them
	v3f out = bend - dir * bend.dotProduct(dir);
	if (out.getLengthSQ() < 1e-10f)
		out = v3f(0, 0, 1) - dir * dir.Z;
	out.normalize();

	const float d = std::clamp(far, std::fabs(first - second) + 1e-4f, first + second - 1e-4f);
	const float along = (first * first - second * second + d * d) / (2 * d);
	const float across = std::sqrt(std::max(first * first - along * along, 0.0f));
	return root + dir * along + out * across;
}

LegPoints leg(const Rig &rig, const Leg &leg, v3f top, v3f ankle, v3f ahead, v3f down)
{
	const float upper = rig.bones[leg.upper].length, lower = rig.bones[leg.lower].length;
	// (a sprawled leg's out and up: a lizard's elbow and knee stand above its foot, beside its body)
	const v3f outward = ahead.crossProduct(down) * leg.side;
	const v3f bend = (leg.fold == Fold::Fore ? -ahead : ahead) * (1 - leg.splay) + (outward - down * 1.6f) * leg.splay;
	if (leg.meta < 0) {
		const v3f knee = twoBones(top, ankle, upper, lower, bend);
		return { top, knee, ankle, ankle };
	}
	const float meta = rig.bones[leg.meta].length;
	if (leg.fold != Fold::Hind) {
		// A front cannon hangs about plumb, leaning with the leg: halfway between straight down
		// and the line from the shoulder to the foot; a bird's stands plumber, its heel back of its toes.
		v3f along = ankle - top;
		along.normalize();
		v3f cannon = leg.fold == Fold::Bird ? down * 3 + along - ahead * 0.4f : down + along;
		cannon.normalize();
		const v3f hock = reachable(top, ankle, along, cannon, meta, upper + lower, std::fabs(upper - lower) + 0.02f * (upper + lower));
		return { top, twoBones(top, hock, upper, lower, bend), hock, ankle };
	}
	// A hind cannon stays parallel to the thigh. Each guess at the thigh moves the hock, which
	// moves the thigh: three rounds settle it well under a millimetre.
	v3f thigh = down + ahead * 0.5f;
	thigh.normalize();
	v3f hock, knee;
	for (int i = 0; i < 3; i++) {
		hock = ankle - thigh * meta;
		knee = twoBones(top, hock, upper, lower, bend);
		thigh = knee - top;
		thigh.normalize();
	}
	v3f along = ankle - top;
	along.normalize();
	const v3f held = reachable(top, ankle, along, thigh, meta, upper + lower, std::fabs(upper - lower) + 0.02f * (upper + lower));
	if (held != hock)
		return { top, twoBones(top, held, upper, lower, bend), held, ankle };
	return { top, knee, hock, ankle };
}

namespace {
v3f reachable(v3f top, v3f ankle, v3f along, v3f cannon, float meta, float upper, float least)
{
	const auto fits = [&](v3f hock) {
		const float d = (hock - top).getLength();
		return d <= upper * 0.999f && d >= least;
	};
	const v3f held = ankle - cannon * meta;
	if (fits(held))
		return held;
	// too far: lean along the leg's line; too near (a leg folded tight): lean away from it
	const v3f toward = (held - top).getLength() >= least ? along : -along;
	for (int i = 1; i <= 8; i++) {
		v3f dir = cannon + (toward - cannon) * (float(i) / 8);
		dir.normalize();
		const v3f hock = ankle - dir * meta;
		if (fits(hock))
			return hock;
	}
	return ankle - toward * meta;
}
} // namespace

} // namespace fauna::reach
