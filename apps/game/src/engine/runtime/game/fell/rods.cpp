// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/fell/rods.h"

#include "src/engine/build/make/place/terra_flora.h"
#include "library/universe/form/shape/shape.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace fell::rods {

std::vector<piece::Machine::Rod> of(const Trees::Tree &tree, double plane, double butt, v3s16 origin)
{
	constexpr float S = shape::STEPS;
	// a beam's sixteenths from the foot's least corner, on the machine's grid (node n spans n ± 0.5)
	const v3f corner = v3f::from(tree.foot - origin) - v3f(0.5f);
	const float cut = (float)(plane - tree.foot.Y * S); // the break, sixteenths over the foot's floor
	std::vector<terra::Stood> limbs;
	std::vector<v3f> twigs;
	for (const terra::Stood &b : terra::stoodBeams(*tree.grown, tree.sprig)) {
		if (std::max(b.from.Y, b.to.Y) <= cut)
			continue;
		if (b.world && b.half / S >= THINNEST)
			limbs.push_back(b);
		else
			twigs.push_back(b.to.Y > cut ? b.to : b.from);
	}
	// the thickest first: past the most, the rest are the crown's
	std::sort(limbs.begin(), limbs.end(), [](const terra::Stood &a, const terra::Stood &b) { return a.half > b.half; });
	for (size_t i = MOST; i < limbs.size(); i++)
		twigs.push_back(limbs[i].to);
	limbs.resize(std::min(limbs.size(), MOST));
	std::vector<piece::Machine::Rod> out;
	for (terra::Stood b : limbs) {
		if (std::min(b.from.Y, b.to.Y) < cut + LOW * S) {
			// a limb low by the break reaching out more than up would snap as it's fallen on: till breaking does that
			// (sprint 155's chunks) it doesn't hold the tree up (its wood is still weighed: it's the machine's)
			const v3f along = b.to - b.from;
			if (std::fabs(along.Y) < along.getLength() * STEEP)
				continue;
			b.half = std::min(b.half, (float)butt * BUTT);
		}
		const float r = b.half / S;
		// none starts in the stump: a rod's round end reaches its radius past its end, so its low end is moved up
		// along it till that's clear of the break (one too level to be, low by it, is left out)
		v3f &under = b.from.Y < b.to.Y ? b.from : b.to;
		const v3f over = b.from.Y < b.to.Y ? b.to : b.from;
		const float clear = cut + b.half;
		if (under.Y < clear) {
			const v3f along = over - under;
			const float length = along.getLength();
			if (length <= 0 || along.Y / length < 0.1f)
				continue;
			const float s = (clear - under.Y) / (along.Y / length);
			if (s >= length)
				continue;
			under += along * (s / length);
		}
		out.push_back({ corner + b.from / S, corner + b.to / S, r, 0 });
	}
	// the crown: a puff for each two nodes' cube its twigs end in, at their middle
	std::map<v3s16, std::pair<v3f, int>> puffs;
	for (const v3f &t : twigs) {
		const v3f at = corner + t / S;
		auto &[sum, n] = puffs[v3s16((s16)std::floor(at.X / 2), (s16)std::floor(at.Y / 2), (s16)std::floor(at.Z / 2))];
		sum += at;
		n++;
	}
	for (const auto &[cell, p] : puffs) {
		const v3f at = p.first / (float)p.second;
		if ((at.Y - corner.Y) * S - PUFF * S >= cut) // (one low enough to be in the stump is left out)
			out.push_back({ at, at, PUFF, LEAVES });
	}
	return out;
}

std::vector<piece::Machine::Rod> clear(std::vector<piece::Machine::Rod> rods, const std::function<bool(v3f)> &solid)
{
	constexpr float STEP = 0.25f; // nodes between the points tried along one
	const auto inside = [&](const piece::Machine::Rod &r) {
		// its surface: rings round it a step apart, eight points each, from cap to cap, and its middle line
		const v3f along = r.b - r.a;
		const float length = along.getLength();
		const v3f way = length > 1e-4f ? along / length : v3f(0, 1, 0);
		v3f side = way.crossProduct(std::fabs(way.Y) < 0.9f ? v3f(0, 1, 0) : v3f(1, 0, 0)).normalize();
		const v3f up = way.crossProduct(side);
		const int n = std::max(1, (int)std::ceil((length + 2 * r.radius) / STEP));
		for (int i = 0; i <= n; i++) {
			const float t = -r.radius + (length + 2 * r.radius) * i / n; // along it from a, past each end by its radius
			const v3f middle = r.a + way * std::clamp(t, 0.f, length);
			// (past an end, the cap's ring is narrower)
			const float over = t < 0 ? -t : t > length ? t - length : 0;
			const float ring = std::sqrt(std::max(0.f, r.radius * r.radius - over * over)) * 0.95f;
			const v3f at = r.a + way * t;
			if (solid(middle))
				return true;
			for (int k = 0; k < 8; k++) {
				const float angle = k * (float)M_PI / 4;
				if (solid(at + (side * std::cos(angle) + up * std::sin(angle)) * ring))
					return true;
			}
		}
		return false;
	};
	rods.erase(std::remove_if(rods.begin(), rods.end(), inside), rods.end());
	return rods;
}

} // namespace fell::rods
