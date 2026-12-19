// Terraverse: a look at a river where someone stood (sprint 134): `--probe river` on a copy of
// a world, PROBE_AT="x,y,z" (nodes). Prints, per column round it, its field's surface and what
// the map holds from a few nodes under it to a few over: a river's held water, fills, ground.
// A look, not a check: nothing passes or fails.
#include "tests/probe/probe.h"

#include "library/universe/form/shape/shape.h"
#include "library/universe/matter/fill/fill.h"
#include "src/server/server.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/map.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace probe {

void river(Context &c)
{
	const char *at = std::getenv("PROBE_AT");
	if (!at)
		throw BaseException("probe river: PROBE_AT=\"x,y,z\" (nodes)");
	int x = 0, y = 0, z = 0;
	if (std::sscanf(at, "%d,%d,%d", &x, &y, &z) != 3)
		throw BaseException("probe river: PROBE_AT isn't x,y,z");
	const v3s16 p((s16)x, (s16)y, (s16)z);
	const char *r = std::getenv("PROBE_R"); // (how far round: 6 unless said)
	const s16 R = r ? (s16)std::atoi(r) : 6;
	c.emerge(p - v3s16(R + 2, 10, R + 2), p + v3s16(R + 2, 10, R + 2), [&c, p, R] {
		// PROBE_CLEAR: the fills round it emptied first, to see what the matter makes of the river anew
		if (std::getenv("PROBE_CLEAR")) {
			Map &map = c.env().getMap();
			for (s16 z = p.Z - R; z <= p.Z + R; z++)
				for (s16 y = p.Y - 10; y <= p.Y + 10; y++)
					for (s16 x = p.X - R; x <= p.X + R; x++)
						if (map.getFill(v3s16(x, y, z)))
							map.setFill(v3s16(x, y, z), fill::Fill{});
		}
		c.after(20, [&c, p, R] { // (the matter run a while, as it would round a player)
			Map &map = c.env().getMap();
			const NodeDefManager *ndef = c.server()->getNodeDefManager();
			const rivers::Field *field = terraRiverField(c.server()->world());
			const rivers::RiseOf rise = terraRiseOf(c.server()->world());
			for (s16 dz = -R; dz <= R; dz++)
				for (s16 dx = -R; dx <= R; dx++) {
					const s16 cx = p.X + dx, cz = p.Z + dz;
					std::string line = format("RIVER %d %d eta ", cx, cz);
					const std::optional<float> eta = field ? field->at(cx, cz, rise) : std::nullopt;
					const std::optional<rivers::Base> base = field ? field->base(cx, cz) : std::nullopt;
					line += eta ? format("%.2f (gen %.2f) |", *eta / 16, base->surface) : std::string("none |");
					for (s16 cy = p.Y + 4; cy >= p.Y - 6; cy--) {
						const v3s16 q(cx, cy, cz);
						const MapNode n = map.getNode(q);
						const ContentFeatures &f = ndef->get(n);
						std::string cell;
						if (f.drawtype == NDT_LIQUID)
							cell = (n.getParam2() & fill::HELD) ? ((n.getParam2() & fill::LAKE) ? "L" : "W") : "w";
						else if (const std::optional<shape::Shape> sh = map.solidShape(q)) {
							int top = 0; // (its highest sixteenth's top at the column's middle)
							for (int l = 15; l >= 0 && !top; l--)
								if (sh->has(v3s16(8, l, 8)))
									top = l + 1;
							cell = format("s%d", top);
						}
						else if (f.walkable)
							cell = "#";
						else
							cell = ".";
						if (const fill::Fill *fl = map.getFill(q); fl && f.drawtype != NDT_LIQUID)
							cell += format("+F%d", fl->amount * 16 / 255);
						line += format(" %d:%s", cy, cell.c_str());
					}
					c.say(line);
				}
			c.finish();
		});
	});
}

} // namespace probe
