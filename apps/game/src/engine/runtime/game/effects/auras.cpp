// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/effects/auras.h"

#include "src/engine/runtime/game/people.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/effects/played.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include <set>

namespace effects_played {

namespace {
// Where a held thing is, from its holder's feet, in their axes (x right, y up, z ahead): their right hand
const v3f HAND(0.35f, 1.05f, 0.3f);
} // namespace

std::unique_ptr<Auras> Auras::boot(Opts o)
{
	for (const auto &[item, effect] : o.auras)
		if (!o.played.has(effect))
			throw BaseException("TypeScript mods: " + item + "'s aura is " + effect + ", which no mod declared (content.effects)");
	return std::unique_ptr<Auras>(new Auras(std::move(o)));
}

void Auras::step()
{
	std::set<std::string> here;
	for (RemotePlayer *player : o.world.env->getPlayers()) {
		PlayerSAO *sao = player->getPlayerSAO();
		if (!sao)
			continue;
		const std::string name = player->getName();
		here.insert(name);
		ItemStack selected;
		const std::string item = sao->getWieldedItem(&selected).name;
		Worn &worn = m_worn[name];
		if (worn.item == item)
			continue;
		if (worn.effect)
			o.played.stop(worn.effect);
		worn = { item, 0 };
		if (const auto aura = o.auras.find(item); aura != o.auras.end())
			worn.effect = o.played.play({ .name = aura->second, .at = HAND, .object = sao->getId() });
	}
	for (auto it = m_worn.begin(); it != m_worn.end();) {
		if (here.count(it->first)) {
			++it;
			continue;
		}
		if (it->second.effect)
			o.played.stop(it->second.effect);
		it = m_worn.erase(it);
	}
}

} // namespace effects_played
