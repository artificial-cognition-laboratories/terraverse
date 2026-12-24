#include "src/server/runtime/mods/modapi/worn.h"

#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/inventorymanager.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/server.h"

namespace modapi {

namespace {
// Which slot (1–4) an item fits, 0 for none.
int fits(const IItemDefManager &defs, const ItemStack &stack);
}

Worn::Worn(Opts o) :
	m_server(o.server),
	m_outbox(o.outbox)
{}

sidecar::Entries Worn::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [name] → [head, chest, legs, feet]
		{ Call::PlayerWorn, [this](const Args &a) {
			RemotePlayer *rp = m_server.getEnv().getPlayer(a.string(0));
			if (!rp || rp->getPeerId() == PEER_ID_INEXISTENT || !rp->getPlayerSAO())
				throw Refusal("PLAYER_GONE", a.string(0) + " isn't here");
			const std::array<std::string, 4> worn = of(*rp->getPlayerSAO());
			return answers::strings({ worn.begin(), worn.end() });
		} },
	};
}

std::optional<std::string> Worn::refuses(const IMoveAction &move, Inventory &from, Inventory &to) const
{
	const IItemDefManager &defs = *m_server.getItemDefManager();
	const InventoryList *source = from.getList(move.from_list), *dest = to.getList(move.to_list);
	if (!source || !dest)
		return std::nullopt;
	const ItemStack moving = source->getItem(move.from_i);
	// what's moved in must fit the slot; what's there, swapped out to where it came from, must fit that if it's worn
	if (move.to_list == LIST && move.to_i >= 0 && fits(defs, moving) != move.to_i + 1) {
		const int f = fits(defs, moving);
		return f ? "That's worn on the " + std::string(SLOTS[f - 1]) : "That isn't worn";
	}
	const ItemStack there = move.to_i >= 0 ? dest->getItem(move.to_i) : ItemStack();
	if (move.from_list == LIST && !there.empty() && fits(defs, there) != move.from_i + 1)
		return "That doesn't go there";
	return std::nullopt;
}

void Worn::changed(PlayerSAO &who)
{
	if (!m_outbox.wants(sidecar::Event::PlayerWore) || !who.getPlayer())
		return;
	const std::array<std::string, 4> worn = of(who);
	m_outbox.post(sidecar::Event::PlayerWore, 5, [&](sidecar::mp::Writer &w) {
		w.string(who.getPlayer()->getName());
		for (const std::string &item : worn)
			w.string(item);
	});
}

std::array<std::string, 4> Worn::of(PlayerSAO &who) const
{
	std::array<std::string, 4> out;
	const InventoryList *list = who.getInventory()->getList(LIST);
	for (u32 i = 0; list && i < 4 && i < list->getSize(); i++)
		out[i] = list->getItem(i).name;
	return out;
}

namespace {

int fits(const IItemDefManager &defs, const ItemStack &stack)
{
	if (stack.empty())
		return 0;
	return itemgroup_get(defs.get(stack.name).groups, "wear");
}

} // namespace

} // namespace modapi
