// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/pierce.h"

#include "library/universe/arms/src/ballistics.h"
#include "library/universe/matter/matter/matter.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/materials/hardness.h"
#include "src/engine/engine.h"
#include "src/engine/platform/util/math/numeric.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace arms::pierce {

namespace {
constexpr float STEP = 1 / 32.f; // nodes: how finely what it's in is felt
constexpr float DEEPEST = 1.5f;  // nodes it's followed through at most

// What it takes to push a block aside, J a m³ of hole (Pa): what it takes to crush what it's of, and to shove that out
// of the way, for as much of the block as it fills
constexpr double SHOVED = 3;
// What a kind of blend takes when it says no strength of its own (MPa)
struct Unsaid { matter::BlendKind kind; double mpa; };
constexpr Unsaid UNSAID[] = {
	{ matter::BlendKind::Sediment, 8 }, // sand and soil stop a bullet in under a metre
	{ matter::BlendKind::Soil, 8 },
	{ matter::BlendKind::Clay, 8 },
	{ matter::BlendKind::Organic, 40 }, // wood
	{ matter::BlendKind::Glass, 100 },
	{ matter::BlendKind::Metal, 300 },
};
constexpr double OTHERWISE = 70; // MPa: what's of nothing in particular, as soft rock

double mpaOf(const std::string &id, const matter::Matter &table)
{
	if (const std::optional<double> said = hardness::strength(id, table))
		return *said;
	for (const matter::Blend &b : table.blends())
		if (b.id == id)
			for (const Unsaid &u : UNSAID)
				if (u.kind == b.kind)
					return u.mpa;
	return OTHERWISE;
}

double resists(const ContentFeatures &f, const matter::Matter &table)
{
	double mpa = OTHERWISE, filled = 1;
	if (f.matter && !f.matter->matter.empty()) {
		mpa = mpaOf(f.matter->matter, table);
		filled = f.matter->share;
	} else if (f.family && !f.family->points.empty()) {
		mpa = 0;
		filled = f.family->share;
		for (const auto &[id, share] : f.family->points.front())
			mpa += share * mpaOf(id, table);
	}
	return SHOVED * mpa * 1e6 * filled;
}

// What it takes to go on at `p` (nodes): none in the open
double at(engine::World &world, v3f p)
{
	const v3s16 node = floatToInt(p * BS, BS);
	Map &map = world.env->getMap();
	const MapNode n = map.getNode(node);
	const ContentFeatures &f = world.nodes.get()->get(n);
	if (!f.walkable)
		return 0;
	std::vector<aabb3f> boxes;
	n.getCollisionBoxes(world.nodes.get(), &boxes, n.getNeighbors(node, &map));
	const v3f in = p * BS - intToFloat(node, BS);
	const bool inside = std::any_of(boxes.begin(), boxes.end(), [&](const aabb3f &box) { return box.isPointInside(in); });
	return inside ? resists(f, serverMatter(world).table) : 0;
}
} // namespace

std::optional<Out> through(engine::World &world, v3f from, v3f dir, const Shot &shot, float speed)
{
	const double hole = M_PI / 4 * shot.diameter * shot.diameter * STEP; // m³ a step
	double left = ballistics::energy(shot, speed);
	for (float d = STEP / 2; d < DEEPEST; d += STEP) {
		const double pays = at(world, from + dir * d) * hole;
		if (pays == 0 && d > STEP)
			return Out{ .at = from + dir * d, .speed = (float)std::sqrt(2 * left / shot.mass) };
		left -= pays;
		if (left <= 0)
			return std::nullopt;
	}
	return std::nullopt;
}

} // namespace arms::pierce
