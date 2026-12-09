// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/game/fell/log.h"

#include <cmath>
#include <stdexcept>

namespace fell::log {

std::vector<Block> lay(v3s16 start, int axis, int sign, const std::vector<double> &radii)
{
	if ((axis != 0 && axis != 2) || (sign != 1 && sign != -1))
		throw std::invalid_argument("fell::log: a log lies along x or z, one way or the other");
	constexpr int S = shape::STEPS;
	// across it: the two other axes, the first and second
	const int a = axis == 0 ? 1 : 0, b = axis == 0 ? 2 : 1;
	std::vector<Block> out;
	for (int i = 0; i < (int)radii.size(); i++) {
		const double r = radii[i];
		// nodes either side of the middle one a round this wide reaches into
		const int beside = r > S / 2.0 ? (int)std::ceil((r - S / 2.0) / S) : 0;
		for (int du = -beside; du <= beside; du++)
			for (int dv = -beside; dv <= beside; dv++) {
				shape::Shape s;
				size_t cells = 0;
				for (int u = 0; u < S; u++)
					for (int v = 0; v < S; v++) {
						const double pu = du * S + u + 0.5 - S / 2.0, pv = dv * S + v + 0.5 - S / 2.0;
						if (pu * pu + pv * pv > r * r)
							continue;
						for (int w = 0; w < S; w++) {
							v3s16 c;
							c[axis] = (s16)w;
							c[a] = (s16)u;
							c[b] = (s16)v;
							s.set(c, true);
						}
						cells += S;
					}
				if (cells == 0)
					continue;
				v3s16 at = start;
				at[axis] += (s16)(sign * i);
				at[a] += (s16)du;
				at[b] += (s16)dv;
				out.push_back({ at, i, cells == (size_t)shape::CELLS ? std::nullopt : std::optional<shape::Shape>(s), cells });
			}
	}
	return out;
}

} // namespace fell::log
