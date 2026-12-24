// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/beds/beds.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include <sstream>

namespace beds {

namespace {
constexpr const char *META = "bed"; // a player's bed, "x,y,z"
bool isBed(engine::World &world, v3s16 at);
std::optional<v3s16> parsed(const std::string &s);
} // namespace

bool Beds::use(engine::World &world, PlayerSAO *player, v3s16 at, bool night)
{
	if (!isBed(world, at))
		return false;
	std::ostringstream s;
	s << at.X << ',' << at.Y << ',' << at.Z;
	player->getMeta().setString(META, s.str());
	const std::string name = player->getPlayer()->getName();
	m_asleep.erase(name);
	if (night)
		m_asleep[name] = at;
	return true;
}

bool Beds::step(engine::World &world)
{
	for (auto it = m_asleep.begin(); it != m_asleep.end();) {
		RemotePlayer *p = world.env->getPlayer(it->first);
		PlayerSAO *sao = p ? p->getPlayerSAO() : nullptr;
		const bool there = sao && isBed(world, it->second) && (sao->getBasePosition() / BS).getDistanceFrom(intToFloat(it->second, 1.f)) <= STAYS;
		it = there ? std::next(it) : m_asleep.erase(it);
	}
	if (m_asleep.empty())
		return false;
	size_t here = 0;
	for (RemotePlayer *p : world.env->getPlayers())
		here += p->getPlayerSAO() ? 1 : 0;
	return m_asleep.size() >= here;
}

std::optional<v3f> Beds::respawn(engine::World &world, PlayerSAO *player)
{
	const std::optional<v3s16> bed = parsed(player->getMeta().getString(META));
	if (!bed || !isBed(world, *bed))
		return std::nullopt;
	// on it, a little above: the body finds its feet
	return intToFloat(*bed + v3s16(0, 1, 0), BS);
}

namespace {

bool isBed(engine::World &world, v3s16 at)
{
	bool loaded;
	const MapNode n = world.env->getMap().getNode(at, &loaded);
	return loaded && world.nodes->get(n).groups.count("bed") != 0;
}

std::optional<v3s16> parsed(const std::string &s)
{
	int x, y, z;
	char c1, c2;
	std::istringstream in(s);
	if (!(in >> x >> c1 >> y >> c2 >> z) || c1 != ',' || c2 != ',')
		return std::nullopt;
	return v3s16(x, y, z);
}

} // namespace

} // namespace beds
