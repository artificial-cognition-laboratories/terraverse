// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/magic/casting.h"

#include "src/client/app/shell/host/ui.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/shared/game/items/inventory.h"
#include <algorithm>
#include <json/json.h>

namespace magic {

bool Casting::update(float dtime, Button dig, v3f aim)
{
	const bool pressed = dig == Button::Down && m_was == Button::Up;
	m_was = dig;
	m_wait = std::max(m_wait - dtime, 0.f);
	LocalPlayer *player = m_opts.client->getEnv().getLocalPlayer();
	ItemStack selected, hand;
	const std::string item = player->getWieldedItem(&selected, &hand).name;
	const Json::Value &spells = m_opts.ui.get("magic");
	if (item.empty() || !spells.isObject() || !spells.isMember(item))
		return false;
	if (!pressed || m_wait > 0 || aim.getLengthSQ() == 0)
		return true;
	m_wait = spells[item]["cooldown"].asFloat();
	aim.normalize();
	Json::Value payload;
	payload["aim"].append(aim.X);
	payload["aim"].append(aim.Y);
	payload["aim"].append(aim.Z);
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	m_opts.client->sendUiEvent("magic.cast", Json::writeString(writer, payload));
	return true;
}

} // namespace magic
