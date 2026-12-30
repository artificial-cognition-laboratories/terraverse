// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/stats/stats.h"

#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/build/define/items/inventory.h"
#include <numeric>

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

Table::Blow Table::blow(ServerActiveObject &to, float harm, const PlayerHPChangeReason &why) const
{
	const size_t physical = (size_t)Element::Physical, e = (size_t)element(why.element).value_or(Element::Physical);
	std::array<float, (size_t)Element::Count> by{};
	by[e] = harm;
	if (const std::string *striker = nameOf(why.object)) {
		const Stats &s = of(*striker);
		by[e] *= s.dealt[e];
		// a blow by hand with an imbued blade: its element's harm on top
		if (why.type == PlayerHPChangeReason::PLAYER_PUNCH && why.element.empty() && why.by_hand) {
			ItemStack hand;
			static_cast<PlayerSAO *>(why.object)->getWieldedItem(&hand);
			if (const auto it = m_imbued.find(hand.name); it != m_imbued.end())
				by[(size_t)it->second.element] += it->second.harm * s.dealt[(size_t)it->second.element];
		}
	}
	// (what they take is of blows struck at them: a fall, a fire underfoot, a mod's set aren't armoured against)
	if (const std::string *self = nameOf(&to); self && why.object)
		for (size_t i = 0; i < by.size(); i++)
			by[i] *= of(*self).taken[i];
	return { .body = by[physical], .element = std::accumulate(by.begin(), by.end(), 0.f) - by[physical] };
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
