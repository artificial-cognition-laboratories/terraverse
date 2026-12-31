// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/magic/casting.h"

#include "src/client/world/session/ui_values.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/items/inventory.h"
#include <algorithm>
#include <json/json.h>

namespace magic {

namespace {
constexpr float KEEP = 0.3f; // s before a cooldown's over that a press is kept for it
} // namespace

bool Casting::update(float dtime, Button dig, const arms::Sight::Aim &aim)
{
	const bool pressed = dig == Button::Down && m_was == Button::Up;
	m_was = dig;
	for (auto &[item, wait] : m_wait)
		wait = std::max(wait - dtime, 0.f);
	LocalPlayer *player = m_opts.client->getEnv().getLocalPlayer();
	ItemStack selected, hand;
	const std::string item = player->getWieldedItem(&selected, &hand).name;
	const Json::Value &spells = m_opts.ui.get("magic");
	if (item.empty() || !spells.isObject() || !spells.isMember(item))
		return false;
	float &wait = m_wait[item];
	if (pressed && wait > 0 && wait <= KEEP)
		m_kept = item;
	const bool kept = m_kept == item && wait <= 0;
	if (m_kept != item)
		m_kept.clear(); // (another taken up: what was kept is dropped)
	if ((!pressed && !kept) || wait > 0)
		return true;
	m_kept.clear();
	wait = spells[item]["cooldown"].asFloat();
	// along the aim, from the staff's tip as it's drawn (arms/sight.h)
	Json::Value payload;
	for (const float f : { aim.dir.X, aim.dir.Y, aim.dir.Z })
		payload["aim"].append(f);
	for (const float f : { aim.from.X, aim.from.Y, aim.from.Z })
		payload["from"].append(f);
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	m_opts.client->sendUiEvent("magic.cast", Json::writeString(writer, payload));
	return true;
}

} // namespace magic
