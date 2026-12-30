#include "src/engine/runtime/state/world/spawn.h"
#include "src/server/runtime/mods/modapi/worlds.h"
#include "src/server/runtime/planet/travel.h"

#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/server.h"
#include "src/server/runtime/clock/clock.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/build/make/mapgen.h"
#include <cmath>

namespace modapi {

Worlds::Worlds(Opts o) :
	m_server(o.server),
	m_clock(o.clock)
{}

sidecar::Entries Worlds::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	namespace answers = sidecar::answers;
	return {
		{ Call::WorldTime, [this](const Args &a) -> sidecar::Answer {
			std::optional<WorldClock::Reading> r = m_clock.at(a.vec(0));
			return [r = std::move(r)](sidecar::mp::Writer &w) {
				if (!r)
					return w.nil();
				w.array(7);
				w.string(r->body);
				w.integer(r->year);
				w.integer(r->day);
				w.number(r->hour);
				w.number(r->daylight);
				w.string(r->season);
				w.number(r->day_seconds);
			};
		} },
		{ Call::WorldSpawn, [this](const Args &a) {
			if (!m_server.atlas() && a.string(0) == WorldClock::FLAT) // no planet: the map's own spawn
				return answers::vec(std::optional<v3f>(findSpawn(m_server.world()) / BS));
			const int b = terraBody(m_server.world(), a.string(0));
			const std::optional<v3s16> at = b < 0 ? std::nullopt : travel::spawnOf(m_server, b);
			return answers::vec(at ? std::optional<v3f>(intToFloat(*at, 1)) : std::nullopt);
		} },
		{ Call::WorldNear, [this](const Args &a) {
			const int b = terraBody(m_server.world(), a.string(0));
			const std::optional<v3s16> at = b < 0 ? std::nullopt : terraLanding(m_server.world(), b, std::pair<double, double>(a.number(1), a.number(2)));
			return answers::vec(at ? std::optional<v3f>(intToFloat(*at, 1)) : std::nullopt);
		} },
		{ Call::WorldGround, [this](const Args &a) -> sidecar::Answer {
			if (!m_server.atlas() && a.string(0) == WorldClock::FLAT) { // no planet: its generator's ground
				const s16 y = m_server.getEmergeManager()->getSpawnLevelAtPoint(
						v2s16((s16)std::floor(a.number(1) + 0.5f), (s16)std::floor(a.number(2) + 0.5f)));
				if (y >= MAX_MAP_GENERATION_LIMIT)
					return [](sidecar::mp::Writer &w) { w.nil(); };
				return answers::number(y);
			}
			const int b = terraBody(m_server.world(), a.string(0));
			const std::optional<s16> y = b < 0 ? std::nullopt
					: terraStand(m_server.world(), b, (s16)std::floor(a.number(1) + 0.5f), (s16)std::floor(a.number(2) + 0.5f));
			if (!y)
				return [](sidecar::mp::Writer &w) { w.nil(); };
			return answers::number(*y);
		} },
	};
}

} // namespace modapi
