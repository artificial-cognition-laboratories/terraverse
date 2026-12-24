#include "src/server/runtime/mods/modapi/drinks.h"

#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/server.h"

namespace modapi {

Drinks::Drinks(Opts o) :
	m_server(o.server),
	m_outbox(o.outbox)
{}

bool Drinks::drunk(PlayerSAO &who)
{
	ItemStack hand;
	who.getWieldedItem(&hand);
	if (hand.empty() || !itemgroup_get(hand.getDefinition(m_server.getItemDefManager()).groups, "drink") || !who.getPlayer())
		return false;
	const std::string item = hand.name;
	hand.remove(1);
	if (who.setWieldedItem(hand))
		m_server.SendInventory(who.getPlayer(), true);
	m_outbox.post(sidecar::Event::PlayerDrank, 2, [&](sidecar::mp::Writer &w) {
		w.string(who.getPlayer()->getName());
		w.string(item);
	});
	return true;
}

} // namespace modapi
