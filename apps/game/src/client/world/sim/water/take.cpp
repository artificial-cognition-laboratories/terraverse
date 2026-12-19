// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/sim/water/take.h"
#include "src/client/world/sim/water/parts.h"
#include "src/client/world/sim/water/region.h"
#include "src/engine/platform/base/constants.h"
#include "library/universe/matter/fill/fill.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include <cmath>

namespace liquids::take {

namespace {
const float SETTLED = 0.002; // of its room: close enough to stop gliding (as Flat's)
void seaFaces(const NodeDefManager &ndef, Region &map, v3s16 p, Shown &s);
} // namespace

Taken of(const NodeDefManager &ndef, Region &map, v3s16 blockpos, const std::unordered_map<u16, Shown> &was, bool ground)
{
	Taken out;
	// the sea's kept as it was unless its ground changed (a fill's change is often; looking is dear)
	if (!ground)
		for (const auto &[k, s] : was)
			if (s.sea)
				out.nodes[k] = s;
	const v3s16 base = blockpos * MAP_BLOCKSIZE;
	for (s16 z = 0; z < MAP_BLOCKSIZE; z++)
		for (s16 y = 0; y < MAP_BLOCKSIZE; y++)
			for (s16 x = 0; x < MAP_BLOCKSIZE; x++) {
				const fill::Fill *f = map.getFill(base + v3s16(x, y, z));
				if (!f)
					continue;
				const u16 k = keys::of(v3s16(x, y, z));
				const float target = f->amount / 255.0f;
				auto old = was.find(k);
				Shown s{ old != was.end() ? old->second.level : target, target, f->r, f->g, f->b };
				out.nodes[k] = s;
				if (std::fabs(s.level - s.target) > SETTLED)
					out.gliding = true;
			}
	// what's gone drains away
	for (const auto &[k, s] : was)
		if (!out.nodes.count(k) && !s.sea && s.level > SETTLED) {
			out.nodes[k] = Shown{ s.level, 0, s.r, s.g, s.b };
			out.gliding = true;
		}
	if (!ground)
		return out;
	// the sea, where it can be seen
	const auto open = [&](v3s16 p) {
		const MapNode n = map.getNode(p);
		return n.getContent() != CONTENT_IGNORE && ndef.get(n).drawtype != NDT_LIQUID && !map.getFill(p);
	};
	for (s16 z = 0; z < MAP_BLOCKSIZE; z++)
		for (s16 y = 0; y < MAP_BLOCKSIZE; y++)
			for (s16 x = 0; x < MAP_BLOCKSIZE; x++) {
				const v3s16 p = base + v3s16(x, y, z);
				const MapNode n = map.getNode(p);
				const ContentFeatures &f = ndef.get(n);
				if (f.drawtype != NDT_LIQUID || !itemgroup_get(f.groups, "liquid_layer"))
					continue;
				bool seen = open(p + v3s16(0, 1, 0));
				for (int i = 0; i < 4 && !seen; i++)
					seen = open(p + SIDES[i]);
				if (!seen)
					continue;
				const bool held = n.getParam2() & fill::HELD;
				const float top = 1; // (a river's top drawn at its field: Faces::riverTop)
				Shown s{ top, top, (u8)f.color.getRed(), (u8)f.color.getGreen(), (u8)f.color.getBlue(), true, held };
				seaFaces(ndef, map, p, s);
				out.nodes[keys::of(v3s16(x, y, z))] = s;
			}
	return out;
}

namespace {

void seaFaces(const NodeDefManager &ndef, Region &map, v3s16 p, Shown &s)
{
	const float above = besideLevel(map, ndef, p + v3s16(0, 1, 0));
	s.top = !(above >= 0 && above <= 1);
	for (int i = 0; i < 4; i++) {
		const v3s16 n = p + SIDES[i];
		const float there = besideLevel(map, ndef, n);
		s.from[i] = there >= 1 || (there < 0 && map.solidShape(n)) ? -1 : s8(std::lround(std::max(0.0f, there) * 16));
	}
}

} // namespace

} // namespace liquids::take
