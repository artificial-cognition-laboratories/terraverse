// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/arms/src/blast.h"

#include <algorithm>
#include <cmath>

namespace blast {

namespace {
// Its scaled distance, no nearer than the fits hold.
double scaled(double metres, double kg) { return std::max(metres / std::cbrt(kg), CLOSEST); }
} // namespace

double tnt(double joules)
{
	return joules / TNT;
}

double overpressure(double metres, double kg)
{
	if (!(kg > 0))
		return 0;
	const double z = scaled(metres, kg);
	const auto sq = [](double v) { return v * v; };
	return AIR * 808 * (1 + sq(z / 4.5)) / std::sqrt((1 + sq(z / 0.048)) * (1 + sq(z / 0.32)) * (1 + sq(z / 1.35)));
}

double impulse(double metres, double kg)
{
	if (!(kg > 0))
		return 0;
	// (scaled: 200 Pa·s/kg^⅓ at Z = 1, falling as Z^-1.3)
	return 200 * std::cbrt(kg) / std::pow(scaled(metres, kg), 1.3);
}

double harm(double pascals)
{
	return std::clamp((pascals - HURTS) / (KILLS - HURTS), 0.0, 1.0);
}

} // namespace blast
