// Terraverse: the check's probe of a disc or a cube world (sprint 188: apps/game/tests/checks/plane.sh).
// The world made headless from its code, an area round it emerged, and every few columns checked:
// inside its edge, bedrock at the bottom with nothing under it, ground over that and nothing solid
// past where the land ends; outside, nothing at all.
#include "tests/probe/probe.h"

#include "src/server/app/server.h"
#include "src/server/world/load/emerge.h"
#include "src/server/world/generate/mapgen_plane.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"

namespace probe {

void planeProbe(Context &c)
{
	const MapgenParams *params = c.server()->getEmergeManager()->mgparams;
	if (params->mgtype != MAPGEN_PLANE)
		throw BaseException("probe plane: the world isn't a disc's or a cube's (mg_name = plane)");
	const std::string code = static_cast<const MapgenPlaneParams *>(params)->code;
	const terragen::Plane plane = *terragen::WorldCode::decode(code).plane;
	const s16 bottom = (s16)(params->water_level - plane.depth());
	const s16 top = (s16)(params->water_level + 320), reach = (s16)(plane.across / 2 + 16);
	c.say(format("PLANE world %s across %d depth %d", plane.shape == terragen::PlaneShape::Cube ? "cube" : "disc",
			plane.across, plane.depth()));
	c.emerge(v3s16(-reach, bottom - 2, -reach), v3s16(reach, top, reach), [&c, plane, bottom, top, reach] {
		int checked = 0, failed = 0, inside = 0, dry = 0;
		const auto fail = [&](const std::string &why) {
			if (failed++ < 10)
				c.say("PLANE fail " + why);
		};
		for (s16 z = -reach; z <= reach; z += 3)
			for (s16 x = -reach; x <= reach; x += 3) {
				checked++;
				const bool in = plane.holds(x, z);
				s16 ground = bottom - 3; // the highest block that isn't air
				for (s16 y = bottom - 2; y <= top; y++)
					if (c.node(v3s16(x, y, z)) != "air")
						ground = y;
				if (!in) {
					if (ground >= bottom - 2)
						fail(format("(%d, %d) is past the edge, but %s is there at %d", x, z, c.node(v3s16(x, ground, z)).c_str(), ground));
					continue;
				}
				inside++;
				if (c.node(v3s16(x, bottom, z)) != "core:bedrock")
					fail(format("(%d, %d) has %s at the bottom, not bedrock", x, z, c.node(v3s16(x, bottom, z)).c_str()));
				if (c.node(v3s16(x, bottom - 1, z)) != "air")
					fail(format("(%d, %d) has %s under its bedrock", x, z, c.node(v3s16(x, bottom - 1, z)).c_str()));
				if (ground <= bottom)
					fail(format("(%d, %d) has nothing over its bedrock", x, z));
				if (ground >= top)
					fail(format("(%d, %d) reaches the top of the area", x, z));
				if (c.node(v3s16(x, ground, z)).find("water") == std::string::npos)
					dry++;
			}
		if (inside == 0 || dry == 0)
			fail(format("%d columns inside, %d of them dry: no land to stand on", inside, dry));
		c.say(format("PLANE pass checked %d %d inside %d dry %d", checked, failed, inside, dry));
		c.finish();
	});
}

} // namespace probe
