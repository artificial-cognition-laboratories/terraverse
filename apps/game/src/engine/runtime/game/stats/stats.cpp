// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/stats/stats.h"

#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/build/define/items/inventory.h"
#include <cmath>

namespace stats {

namespace {
const Stats NONE{};
const std::string *nameOf(ServerActiveObject *o);
}

std::optional<Element> element(std::string_view name)
{
	if (name.empty())
		return Element::Physical;
	for (size_t i = 0; i < ELEMENTS.size(); i++)
		if (ELEMENTS[i] == name)
			return (Element)i;
	return std::nullopt;
}

void Table::imbued(std::map<std::string, Imbue> items)
{
	m_imbued = std::move(items);
}

void Table::set(const std::string &player, const Stats &s)
{
	m_stats[player] = s;
}

void Table::forget(const std::string &player)
{
	m_stats.erase(player);
}

const Stats &Table::of(const std::string &player) const
{
	const auto it = m_stats.find(player);
	return it == m_stats.end() ? NONE : it->second;
}

s32 Table::scaled(ServerActiveObject &to, s32 was, s32 meant, const PlayerHPChangeReason &why) const
{
	if (meant >= was)
		return meant;
	const size_t e = (size_t)element(why.element).value_or(Element::Physical);
	float harm = (float)(was - meant);
	if (const std::string *by = nameOf(why.object)) {
		const Stats &s = of(*by);
		harm *= s.dealt[e];
		// a melee blow (no element, no shot's part) with an imbued blade: its element's harm on top
		if (why.type == PlayerHPChangeReason::PLAYER_PUNCH && why.element.empty() && why.part.empty()) {
			ItemStack hand;
			static_cast<PlayerSAO *>(why.object)->getWieldedItem(&hand);
			if (const auto it = m_imbued.find(hand.name); it != m_imbued.end())
				harm += it->second.harm * s.dealt[(size_t)it->second.element];
		}
	}
	// (what they take is of blows struck at them: a fall, a fire underfoot, a mod's set aren't armoured against)
	if (const std::string *self = nameOf(&to); self && why.object)
		harm *= of(*self).taken[e];
	// (a blow that lands always takes something: armour blunts, it doesn't make a player untouchable)
	return was - std::max<s32>(1, (s32)std::lround(harm));
}

namespace {

const std::string *nameOf(ServerActiveObject *o)
{
	if (!o || o->getType() != ACTIVEOBJECT_TYPE_PLAYER)
		return nullptr;
	const RemotePlayer *p = static_cast<PlayerSAO *>(o)->getPlayer();
	return p ? &p->getName() : nullptr;
}

} // namespace

} // namespace stats
