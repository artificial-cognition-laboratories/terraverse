// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/spec/scale.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/sphere.h"
#include <algorithm>

namespace terragen {

int64_t radiusOf(const WorldCode &code)
{
	return ((int64_t)code.size << (2 * FRAC)) / TWO_PI;
}

int64_t cellBlocksOf(const WorldCode &code)
{
	return blocksOf(gridSphere().spacing(), radiusOf(code));
}

fix blocksPerMetre(const WorldCode &code)
{
	// √ of R / R⊕, with 16 bits more than a fix holds (the smallest world's
	// ratio is 27 / 65 536 as a fix)
	const int64_t ratio = std::min<int64_t>((int64_t)ONE << FRAC, (radiusOf(code) << FRAC) / EARTH_RADIUS_M);
	return sqrtWide64(ratio) >> 8;
}

} // namespace terragen
