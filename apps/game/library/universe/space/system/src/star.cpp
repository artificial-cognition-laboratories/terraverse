// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/space/system/src/star.h"
#include <algorithm>

namespace terragen {

const Star STARS[STAR_COUNT] = {
	{ "M", ratio(8, 100), ratio(30, 100), ratio(45, 100) },
	{ "K", ratio(45, 100), ratio(75, 100), ratio(80, 100) },
	{ "G", ratio(80, 100), ONE, ratio(104, 100) },
	{ "F", ratio(104, 100), ratio(120, 100), ratio(140, 100) },
	{ "A", ratio(140, 100), ratio(170, 100), ratio(210, 100) },
	{ "B", ratio(210, 100), toFix(5), toFix(16) },
	{ "O", toFix(16), toFix(30), toFix(60) },
};

fix luminosity(fix mass)
{
	static const fix MOST = toFix(32000); // below the largest fix, for sunlight to be worked from
	// the main sequence's usual fit; mass⁴ through the Sun, so it's exactly 1
	if (mass >= ratio(43, 100) && mass < toFix(2))
		return pow(mass, toFix(4));
	const fix lg = log2(mass);
	const fix lit = mass < ONE
		? exp2(log2(ratio(23, 100)) + mul(ratio(23, 10), lg))
		: exp2(log2(ratio(14, 10)) + mul(ratio(35, 10), lg));
	return std::min(lit, MOST);
}

fix lifetime(fix mass)
{
	return std::max<fix>(ratio(3, 1000), mul(toFix(10), exp2(-mul(ratio(25, 10), log2(mass)))));
}


} // namespace terragen
