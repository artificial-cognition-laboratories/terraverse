// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2016 celeron55, Perttu Ahola <celeron55@gmail.com>
// Copyright (C) 2014-2016 nerzhul, Loic Blot <loic.blot@unix-experience.fr>

#include "src/engine/runtime/state/objects/remoteplayer.h"
#include <json/json.h>
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"

/*
	RemotePlayer
*/

// The bodies' settings come from the world (engine::WorldSettings), read once by the host. The temporary
// players that only load or save a file take the defaults: they never move or chat.
RemotePlayer::RemotePlayer(const std::string &name, IItemDefManager *idef,
		const engine::WorldSettings::Bodies &bodies):
	Player(name, idef),
	m_chat_limit_per_10sec(bodies.chat_per_10s),
	m_chat_limit_trigger_kick(bodies.chat_kick)
{
	movement_acceleration_default   = bodies.acceleration           * BS;
	movement_acceleration_air       = bodies.acceleration_air       * BS;
	movement_acceleration_fast      = bodies.acceleration_fast      * BS;
	movement_speed_walk             = bodies.walk                   * BS;
	movement_speed_crouch           = bodies.crouch                 * BS;
	movement_speed_fast             = bodies.fast                   * BS;
	movement_speed_climb            = bodies.climb                  * BS;
	movement_speed_jump             = bodies.jump                   * BS;
	movement_liquid_fluidity        = bodies.liquid_fluidity        * BS;
	movement_liquid_fluidity_smooth = bodies.liquid_fluidity_smooth * BS;
	movement_liquid_sink            = bodies.liquid_sink            * BS;
	movement_gravity                = bodies.gravity                * BS;

	// Skybox defaults:
	m_cloud_params  = SkyboxDefaults::getCloudDefaults();
	m_skybox_params = SkyboxDefaults::getSkyDefaults();
	m_sun_params    = SkyboxDefaults::getSunDefaults();
	m_moon_params   = SkyboxDefaults::getMoonDefaults();
	m_star_params   = SkyboxDefaults::getStarDefaults();
}

RemotePlayer::~RemotePlayer()
{
	if (m_sao)
		m_sao->setPlayer(nullptr);
}

RemotePlayerChatResult RemotePlayer::canSendChatMessage()
{
	// Rate limit messages
	u32 now = time(NULL);
	float time_passed = now - m_last_chat_message_sent;
	m_last_chat_message_sent = now;

	// If this feature is disabled
	if (m_chat_limit_per_10sec <= 0.0) {
		return RPLAYER_CHATRESULT_OK;
	}

	m_chat_message_allowance += time_passed * (m_chat_limit_per_10sec / 8.0f);
	if (m_chat_message_allowance > m_chat_limit_per_10sec) {
		m_chat_message_allowance = m_chat_limit_per_10sec;
	}

	if (m_chat_message_allowance < 1.0f) {
		infostream << "Player " << m_name
				<< " chat limited due to excessive message amount." << std::endl;

		// Kick player if flooding is too intensive
		m_message_rate_overhead++;
		if (m_message_rate_overhead > m_chat_limit_trigger_kick) {
			return RPLAYER_CHATRESULT_KICK;
		}

		return RPLAYER_CHATRESULT_FLOODING;
	}

	// Reinit message overhead
	if (m_message_rate_overhead > 0) {
		m_message_rate_overhead = 0;
	}

	m_chat_message_allowance -= 1.0f;
	return RPLAYER_CHATRESULT_OK;
}

void RemotePlayer::onSuccessfulSave()
{
	setModified(false);
	if (m_sao)
		m_sao->getMeta().setModified(false);
}
