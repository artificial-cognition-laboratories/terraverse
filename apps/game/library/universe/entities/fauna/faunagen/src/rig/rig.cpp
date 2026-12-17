// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"

namespace fauna {

float massOf(const std::vector<Bone> &bones)
{
	// a beam's box, less its corners: bodies are rounder than boxes (π/4, an ellipse in its rectangle)
	constexpr float FLESH = 1000.0f, ROUND = 0.785f;
	float kg = 0;
	for (const Bone &bone : bones) {
		const float wide = bone.from.half_wide + bone.to.half_wide, tall = bone.from.half_tall + bone.to.half_tall;
		kg += bone.length * wide * tall * ROUND * FLESH; // (2 × mean half-width) × (2 × mean half-height)
	}
	return kg;
}

} // namespace fauna
