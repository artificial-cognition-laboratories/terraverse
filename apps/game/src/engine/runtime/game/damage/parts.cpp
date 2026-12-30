// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/damage/parts.h"

#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/state/world/objects/serveractiveobject.h"
#include <algorithm>
#include <cmath>

namespace damage {

namespace {
constexpr Part PARTS[] = {
	{ "head", 0.82f, 2.5f, 1.5f },
	{ "body", 0.4f, 1.0f, 1.0f },
	{ "legs", 0.0f, 0.6f, 0.8f },
};
} // namespace

const Part &partAt(const ServerActiveObject &obj, v3f at)
{
	aabb3f box{ v3f(), v3f() };
	if (!obj.getCollisionBox(&box) || box.MaxEdge.Y <= box.MinEdge.Y)
		return PARTS[1];
	const float up = (at.Y * BS - box.MinEdge.Y) / (box.MaxEdge.Y - box.MinEdge.Y);
	for (const Part &part : PARTS)
		if (up >= part.from)
			return part;
	return PARTS[2];
}

std::optional<v3f> met(const ServerActiveObject &obj, v3f from, v3f dir, float reach)
{
	aabb3f box{ v3f(), v3f() };
	if (!obj.getCollisionBox(&box)) // (an absolute box: where it is now)
		return std::nullopt;
	float in = 0, out = reach;
	for (float v3f::*axis : { &v3f::X, &v3f::Y, &v3f::Z }) {
		const float lo = box.MinEdge.*axis / BS - from.*axis, hi = box.MaxEdge.*axis / BS - from.*axis, along = dir.*axis;
		if (std::fabs(along) < 1e-6f) {
			if (lo > 0 || hi < 0)
				return std::nullopt;
			continue;
		}
		in = std::max(in, std::min(lo / along, hi / along));
		out = std::min(out, std::max(lo / along, hi / along));
	}
	return in <= out ? std::optional(from + dir * in) : std::nullopt;
}

} // namespace damage
