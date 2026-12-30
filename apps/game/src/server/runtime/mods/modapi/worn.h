// What players wear (sprint 196): a slot for each of worn::SLOTS, the "worn" list of their inventory, and an
// item fits the one its definition says (`wear`, kept as its group "wear": from 1). The packet handler asks here before
// a move into or out of it, and says here what changed after, for mods to hear (players.on("wear")) and add up.
#pragma once

#include "src/engine/build/define/items/worn.h"
#include "src/server/runtime/mods/sidecar/handlers.h"
#include "src/server/runtime/mods/sidecar/outbox.h"
#include <optional>
#include <string>

struct IMoveAction;
class Inventory;
class IItemDefManager;
class PlayerSAO;
class Server;

namespace modapi {

class Worn {
public:
	struct Opts {
		Server &server;
		sidecar::Outbox &outbox;
	};
	explicit Worn(Opts o);

	sidecar::Entries calls();
	// Why this move can't be made (an item into a slot it doesn't fit, or a swap that would put one there), or none.
	std::optional<std::string> refuses(const IMoveAction &move, Inventory &from, Inventory &to) const;
	// Their worn list may have changed: mods told what they wear now.
	void changed(PlayerSAO &who);

private:
	Server &m_server;
	sidecar::Outbox &m_outbox;
};

} // namespace modapi
