// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/shared/game/species/species.h"
#include "src/client/app/shell/bridge/bodies.h"
#include "src/client/app/shell/bridge/refused.h"
#include "library/world/terragen/src/base/progress.h"
#include "library/world/terragen/src/out/worlds.h"
#include "library/space/system/system.h"
#include "src/server/world/generate/mapgen.h"
#include "src/shared/platform/settings/settings.h"
#include <cmath>
#include <exception>
#include <vector>

namespace shell {

Planetarium::Making Bodies::make(const std::string &code, Tuning tuning)
{
	terragen::WorldCode world;
	try {
		world = terragen::WorldCode::decode(code, tuning);
	} catch (const std::exception &e) {
		throw Refused(std::string("that world code doesn't decode: ") + e.what());
	}
	return [this, code, world, tuning]() -> planetarium::Planetarium::Opts {
		terragen::Step step(code, "system laid out"); // (shell/loading.h)
		if (!m_baked)
			m_baked = far::Baked::load(g_settings->get("game_id"));
		// every body of its system, as the server lays them out (server.cpp); laid
		// out once a shape (40 ms a body): most edits move bodies, not resize them
		std::vector<terragen::Atlas::Params> bodies;
		std::string shape;
		try {
			for (const terragen::BodyWorld &b : terragen::bodyWorlds(world, terragen::Atlas::standard(world.size / (2 * M_PI)))) {
				bodies.push_back(b.atlas);
				shape += terragen::Atlas(b.atlas).code() + ";";
			}
		} catch (const std::exception &e) {
			throw Refused(std::string("that system can't exist: ") + e.what());
		}
		auto laid = m_atlases.find(shape);
		if (laid == m_atlases.end()) {
			if (m_atlases.size() >= 8)
				m_atlases.clear(); // a setting dragged through many: only the latest few kept
			laid = m_atlases.emplace(shape, planet::Atlas(bodies)).first;
		}
		far::Horizon horizon{ code, MapgenParams().water_level, m_baked->content, terragen::shippedTuning(), species::preview() };
		horizon.tuning = tuning;
		return { laid->second, std::move(horizon), m_baked->palette,
			std::make_shared<const terragen::System>(terragen::SystemSpec::forWorld(world.system())) };
	};
}

} // namespace shell
