// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_aabb3d.h"
#include "library/universe/entities/fauna/faunagen/src/voxel/shape.h"
#include <vector>

namespace fauna {

/*
	A body's shape standing, as a field over space: its bones' rounds, each
	rounded into its parent's where they join. What a model's cubes are cut
	from, and what shades their corners (a corner in a crease is darker).
*/
class Field
{
public:
	struct Opts
	{
		const Rig &rig;
		const std::vector<shape::Frame> &frames; // each bone standing
		const std::vector<shape::Round> &rounds;
		float reach = 0; // m past every round still looked at: its fur's (cover::reach)
	};
	explicit Field(Opts opts);

	struct Here
	{
		bool inside; // the body's
		int owner;   // the bone whose cube it is (−1: none near): the first by its part's claim whose round it's in
		             // (the torso's, then the head's, then any), else the nearest
		float own;   // how far it is outside the bone asked about (m)
		float depth; // how far it is inside the body (m; negative outside)
	};
	// What's at `p`, and how far it is from bone `bone`'s own round.
	Here at(v3f p, int bone) const;
	bool inside(v3f p) const { return at(p, 0).inside; }
	// A bone's box: where its round and its rounding reach.
	const aabb3f &box(int bone) const { return m_boxes[size_t(bone)]; }

private:
	Opts m_opts;
	std::vector<aabb3f> m_boxes;
};

} // namespace fauna
