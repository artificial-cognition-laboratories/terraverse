#include "src/server/runtime/mods/modapi/deaths.h"

#include "src/server/server.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include <json/json.h>

namespace modapi {

namespace {
std::string killer(const PlayerHPChangeReason &why);
}

Deaths::Deaths(Opts o) : m_server(o.server) {}

sidecar::Entries Deaths::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [on, reason]
		{ Call::PlayersRespawning, [this](const Args &a) {
			const bool on = a.integer(0) != 0;
			if (!on && a.string(1).empty())
				throw Refusal("ARGUMENT_INVALID", "holding the dead says why, on their screen");
			m_held = on ? "" : a.string(1);
			return answers::none();
		} },
	};
}

void Deaths::health(PlayerSAO &who, s32 was, const PlayerHPChangeReason &why)
{
	RemotePlayer *player = who.getPlayer();
	if (!player)
		return;
	if (who.isDead() && was > 0) {
		shown(*player, killer(why));
	} else if (!who.isDead() && was == 0) {
		m_server.setUi(player, "death", "null");
	}
}

void Deaths::joined(PlayerSAO &who)
{
	if (who.isDead() && who.getPlayer())
		shown(*who.getPlayer(), ""); // (who killed them went with the last run)
}

void Deaths::shown(RemotePlayer &player, const std::string &by)
{
	Json::Value death(Json::objectValue);
	death["by"] = by.empty() ? Json::Value() : Json::Value(by);
	death["held"] = m_held.empty() ? Json::Value() : Json::Value(m_held);
	m_server.setUi(&player, "death", Json::writeString(Json::StreamWriterBuilder(), death));
}

namespace {

// Who killed them, as their screen says it: a player's name, or a creature's species ("fauna:zombie"); "" for neither.
std::string killer(const PlayerHPChangeReason &why)
{
	ServerActiveObject *by = why.object;
	if (!by)
		return "";
	if (by->getType() == ACTIVEOBJECT_TYPE_PLAYER)
		return static_cast<PlayerSAO *>(by)->getPlayer()->getName();
	if (by->getType() == ACTIVEOBJECT_TYPE_LUAENTITY)
		return creatures::speciesOf(*static_cast<EntitySAO *>(by)).value_or("");
	return "";
}

} // namespace

} // namespace modapi
