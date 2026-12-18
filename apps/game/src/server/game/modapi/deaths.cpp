#include "src/server/game/modapi/deaths.h"

#include "src/server/app/server.h"
#include "src/server/game/creatures/creatures.h"
#include "src/server/players/player_sao.h"
#include "src/server/world/state/objects/entity_sao.h"
#include "src/shared/game/objects/remoteplayer.h"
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
		Json::Value death(Json::objectValue);
		const std::string by = killer(why);
		death["by"] = by.empty() ? Json::Value() : Json::Value(by);
		death["held"] = m_held.empty() ? Json::Value() : Json::Value(m_held);
		m_server.setUi(player, "death", Json::writeString(Json::StreamWriterBuilder(), death));
	} else if (!who.isDead() && was == 0) {
		m_server.setUi(player, "death", "null");
	}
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
