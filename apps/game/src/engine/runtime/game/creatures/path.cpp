#include "src/engine/runtime/game/creatures/path.h"

#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/objects/pathfinder.h"
#include "src/server/server.h"
#include "src/engine/platform/base/constants.h"
#include <cmath>

namespace creatures {

namespace {
constexpr float AGAIN = 1.0f;         // s: how often the way is found again
constexpr unsigned SEARCH = 32;       // nodes it looks across
constexpr unsigned JUMP = 1, DROP = 3; // what it steps up, and drops down
}

v3f Path::toward(ServerEnvironment &env, v3f from, v3f to, float dt)
{
	const v3s16 here = floatToInt(from, BS), there = floatToInt(to, BS);
	m_age += dt;
	if (m_age >= AGAIN || there != m_for) {
		m_age = 0;
		m_for = there;
		m_points = get_path(&env.getMap(), env.getServer()->getNodeDefManager(), here, there, SEARCH, JUMP, DROP, PA_PLAIN_NP);
	}
	// past the waypoints it's reached (within half a block across)
	while (!m_points.empty()) {
		const v3f p = intToFloat(m_points.front(), BS);
		if (std::hypot(p.X - from.X, p.Z - from.Z) > 0.5f * BS)
			break;
		m_points.erase(m_points.begin());
	}
	return m_points.empty() ? to : intToFloat(m_points.front(), BS);
}

} // namespace creatures
