// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/melee/melee.h"

#include "src/engine/build/define/forms/forms.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/tool.h"
#include "src/engine/engine.h"
#include "src/engine/platform/util/data/serialize.h"
#include "src/engine/runtime/game/damage/parts.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/game/kinds/kinds.h"
#include "src/engine/runtime/game/wear/wear.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <vector>

namespace melee {

namespace {
constexpr float CRITICAL = 1.75f;  // × a critical blow's harm
constexpr float SWEPT = 0.6f;      // the share of it what's beside takes
constexpr int MOST_SWEPT = 4;
constexpr float PARRY = 0.25f;     // s from raising it that a guard stops a blow whole
constexpr float FRONT = 0.35f;     // the cosine of how far round from where they look a guard covers
constexpr float PERSON = 70;       // kg
constexpr float STAGGERS = 0.35f;  // s a kilogram of blunt head staggers a person's weight
constexpr float LEAST = 0.15f, MOST = 1.2f; // s: under the least it isn't staggered at all
constexpr float SHOVED = 1.6f;     // nodes/s: a player shoved by a fist
constexpr float PARRIED = 0.9f;    // s who's parried is put off for

// It's flesh: a player, or a creature.
bool flesh(const engine::World &world, ServerActiveObject &obj);
v3f middle(const ServerActiveObject &obj);
} // namespace

u32 Melee::strike(PlayerSAO &who, ServerActiveObject &target, float since)
{
	ItemStack selected, hand;
	const ItemStack tool = who.getWieldedItem(&selected, &hand);
	const ToolCapabilities &toolcap = tool.getToolCapabilities(o.world.items.get(), &hand);
	const v3f eyes = who.getEyePosition() / BS, look = interact::lookDir(&who);
	if (!flesh(o.world, target))
		return target.punch((middle(target) - eyes).normalize(), toolcap, &who, since, tool.wear);
	const forms::Fight fight = fightOf(who);
	std::ostringstream swung(std::ios::binary);
	writeU8(swung, AO_CMD_SWING);
	who.tell(swung.str());
	land(who, target, damage::met(target, eyes, look, fight.reach + 1).value_or(middle(target)), 1, since, fight);
	if (fight.arc > 0) {
		std::vector<ServerActiveObject *> near;
		o.world.env->getObjectsInsideRadius(near, who.getEyePosition(), fight.reach * BS, [&](ServerActiveObject *obj) {
			return obj != &who && obj != &target && !obj->isGone() && flesh(o.world, *obj);
		});
		const float within = std::cos(fight.arc * core::DEGTORAD);
		int swept = 0;
		for (ServerActiveObject *obj : near) {
			const v3f at = middle(*obj);
			if (swept == MOST_SWEPT || (at - eyes).normalize().dotProduct(look) < within || !o.world.env->line_of_sight(eyes * BS, at * BS))
				continue;
			land(who, *obj, at, SWEPT, since, fight);
			swept++;
		}
	}
	return getHitParams({}, toolcap, since, tool.wear).wear;
}

void Melee::land(PlayerSAO &who, ServerActiveObject &on, v3f at, float share, float since, const forms::Fight &fight)
{
	ItemStack selected, hand;
	const ItemStack tool = who.getWieldedItem(&selected, &hand);
	const damage::Part &part = damage::partAt(on, at);
	const stats::Stats &s = o.world.stats.of(who.getPlayer()->getName());
	const bool critical = std::uniform_real_distribution<float>(0, 1)(m_random) < fight.crit + s.crit_chance;
	const Landed landed{ .part = part.name, .at = at, .harm = share * part.blow * (critical ? CRITICAL + s.crit_harm : 1), .critical = critical };
	const v3f way = (middle(on) - who.getEyePosition() / BS).normalize();
	on.punch(way, tool.getToolCapabilities(o.world.items.get(), &hand), &who, since, tool.wear, landed);
	// (a creature knocks itself back, by its weight; a player's told)
	if (on.getType() == ACTIVEOBJECT_TYPE_PLAYER && o.world.settings.rules.pvp && !static_cast<PlayerSAO &>(on).isImmortal()) {
		const float hard = SHOVED * shove(who, PERSON).hard;
		o.world.people.push(static_cast<PlayerSAO &>(on).getPeerID(), v3f(way.X * hard, hard * 0.4f, way.Z * hard) * BS);
	}
}

float Melee::past(PlayerSAO &who, const PlayerHPChangeReason &why)
{
	if (!why.by_hand || !why.object || why.object == &who)
		return 1;
	const auto raised = m_raised.find(who.getPlayer()->getName());
	if (raised == m_raised.end())
		return 1;
	v3f from = why.object->getBasePosition() - who.getBasePosition(), look = interact::lookDir(&who);
	from.Y = look.Y = 0;
	if (from.normalize().dotProduct(look.normalize()) < FRONT)
		return 1;
	const forms::Fight fight = fightOf(who);
	wear::use(o.world, who);
	o.world.people.sound({ .media = fight.hafted ? "clash/wood" : "clash/steel", .at = who.getEyePosition() / BS, .hear = 24 });
	if (std::chrono::duration<float>(Clock::now() - raised->second).count() > PARRY)
		return 1 - fight.guard;
	if (auto *creature = dynamic_cast<EntitySAO *>(why.object); creature && creature->kind())
		creature->kind()->staggered(PARRIED);
	return 0;
}

void Melee::step()
{
	std::map<std::string, Clock::time_point> now;
	for (RemotePlayer *player : o.world.env->getPlayers()) {
		PlayerSAO *who = player->getPlayerSAO();
		if (!who)
			continue;
		const auto was = m_raised.find(player->getName());
		const bool up = player->control.place && who->getHP() > 0 && fightOf(*who).guard > 0;
		if (up)
			now[player->getName()] = was == m_raised.end() ? Clock::now() : was->second;
		if (up != (was != m_raised.end())) {
			std::ostringstream os(std::ios::binary);
			writeU8(os, AO_CMD_GUARD);
			writeU8(os, up);
			who->tell(os.str());
		}
	}
	m_raised = std::move(now);
}

Melee::Shove Melee::shove(ServerActiveObject &by, float kg) const
{
	if (by.getType() != ACTIVEOBJECT_TYPE_PLAYER)
		return {};
	const forms::Fight fight = fightOf(static_cast<PlayerSAO &>(by));
	if (fight.kg <= 0)
		return {};
	const float staggers = STAGGERS * fight.kg * fight.blunt * std::sqrt(PERSON / std::max(kg, 1.f));
	return { .hard = std::clamp(std::sqrt(fight.kg) * (0.7f + 0.8f * fight.blunt), 0.5f, 2.5f),
		.staggers = staggers < LEAST ? 0 : std::min(staggers, MOST) };
}

forms::Fight Melee::fightOf(PlayerSAO &who) const
{
	ItemStack held;
	who.getWieldedItem(&held);
	return o.world.terra->forms->fight(o.world.items->get(held.name));
}

namespace {

bool flesh(const engine::World &world, ServerActiveObject &obj)
{
	if (obj.getType() == ACTIVEOBJECT_TYPE_PLAYER)
		return true;
	auto *entity = dynamic_cast<EntitySAO *>(&obj);
	return entity && entity->kind() && entity->kind()->flesh();
}

v3f middle(const ServerActiveObject &obj)
{
	aabb3f box{ v3f(), v3f() };
	return obj.getCollisionBox(&box) ? box.getCenter() / BS : obj.getBasePosition() / BS + v3f(0, 1, 0);
}

} // namespace

} // namespace melee
