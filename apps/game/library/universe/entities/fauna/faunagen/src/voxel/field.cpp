// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/voxel/field.h"
#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>

namespace fauna {

namespace {
constexpr size_t MOST_BONES = 64; // (a rig's: a quadruped has under 30)

// Which bone's a cube is where rounds overlap, by part (least first): the torso's, on the body's one grid, so its
// back and flanks are seamless; then the head's, a clean block on the neck; then whichever is nearest.
// clang-format off
constexpr uint8_t CLAIM[] = {
	0, // Torso
	2, // Neck
	1, // Skull
	1, // Snout
	2, // Ear
	2, // Upper
	2, // Lower
	2, // Meta
	2, // Paw
	2, // Tail
	0, // Wing: a folded wing lies on the flank, over the torso's cubes
	2, // Shank
	2, // Fan
	1, // Horn
};
// clang-format on
static_assert(sizeof(CLAIM) == PARTS, "a claim for every part");
}

Field::Field(Opts opts) : m_opts(opts)
{
	if (opts.rig.bones.size() > MOST_BONES)
		throw std::invalid_argument("a rig of more bones than a model's field holds");
	for (size_t b = 0; b < opts.rig.bones.size(); b++) {
		const shape::Round &r = opts.rounds[b];
		const shape::Frame &f = opts.frames[b];
		const float most = std::max({ r.from.half_wide, r.from.half_tall, r.to.half_wide, r.to.half_tall }) + r.blend + opts.reach;
		aabb3f box(f.from);
		box.addInternalPoint(f.from + f.dir * f.length);
		box.MinEdge -= v3f(most);
		box.MaxEdge += v3f(most);
		m_boxes.push_back(box);
	}
}

Field::Here Field::at(v3f p, int bone) const
{
	const Rig &rig = m_opts.rig;
	const float FAR = std::numeric_limits<float>::max();
	std::array<float, MOST_BONES> d;
	Here here{ false, -1, FAR, -FAR };
	int nearest = -1, claimed = -1;
	for (size_t b = 0; b < rig.bones.size(); b++) {
		d[b] = m_boxes[b].isPointInside(p) ? shape::distance(m_opts.frames[b], m_opts.rounds[b], p) : FAR;
		if (d[b] == FAR)
			continue;
		if (nearest < 0 || d[b] < d[size_t(nearest)])
			nearest = int(b);
		const auto claim = [&](size_t of) { return CLAIM[size_t(rig.bones[of].part)]; };
		if (d[b] <= 0 && (claimed < 0 || claim(b) < claim(size_t(claimed)) || (claim(b) == claim(size_t(claimed)) && d[b] < d[size_t(claimed)])))
			claimed = int(b);
	}
	here.owner = claimed >= 0 ? claimed : nearest;
	if (bone >= 0 && size_t(bone) < rig.bones.size())
		here.own = d[size_t(bone)];
	// inside if any bone is, its joints rounded into its parent's
	for (size_t b = 0; b < rig.bones.size(); b++) {
		if (d[b] == FAR)
			continue;
		const int parent = rig.bones[b].parent;
		const float there = parent >= 0 && d[size_t(parent)] < FAR ? shape::blend(d[b], d[size_t(parent)], m_opts.rounds[b].blend) : d[b];
		here.depth = std::max(here.depth, -there);
	}
	here.inside = here.depth >= 0;
	return here;
}

} // namespace fauna
