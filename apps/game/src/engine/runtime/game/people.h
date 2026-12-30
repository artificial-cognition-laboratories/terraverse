// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/engine/platform/network/networkprotocol.h"
#include <functional>
#include <optional>
#include <string>

class Inventory;
class NetworkPacket;
struct PlayerHPChangeReason;
class PlayerSAO;
class RemotePlayer;
struct ParticleParameters;
struct ParticleSpawnerParameters;
namespace breaking { struct Hit; }
namespace damage { struct Dealt; }

namespace engine {

// A sound played once from a place: a mod's media, heard within `hear` nodes of `at`.
struct Sound
{
	std::string media;
	v3f at;
	float hear = 0;
};

/*
	What the world's mechanics ask of the people in it, answered by whoever hosts it (the server). Digging, arms,
	magic and the rest decide what happens to the world; telling a player, what they may do and what mods say of
	it is the host's, so the engine never holds a network or an account. Set once before the world runs
	(World::people), and a mechanic may call any. A test's host answers them as it likes.
*/
struct People
{
	enum class Act { Break, Place };

	// What they're told.
	std::function<void(const std::string &name, const std::string &line)> notify; // a line shown to a player
	std::function<void(RemotePlayer *, const std::string &key, const std::string &json)> ui; // a panel's state
	std::function<void(RemotePlayer *, bool keep)> inventory;                     // their inventory sent again
	std::function<void(RemotePlayer *, const breaking::Hit &)> struck;            // a hit's chips shown to them
	std::function<void(RemotePlayer *, const damage::Dealt &)> dealt;             // what their blow took, shown to them
	std::function<void(session_t peer, v3f added)> push;                          // their velocity, added (BS)
	std::function<void(NetworkPacket &)> send;                                    // a packet to its peer
	// Their body, as the world changed it: where it is (moved, or moved by), a block they must have again now,
	// its health (hurt: as it changed, from `was`; health: told again as it is) and its breath.
	std::function<void(PlayerSAO *)> moved;
	std::function<void(session_t peer, v3f added)> movedBy;
	std::function<void(session_t peer, v3s16 block)> block;
	std::function<void(PlayerSAO *, s32 was, const PlayerHPChangeReason &)> hurt;
	std::function<void(PlayerSAO *)> health;
	std::function<void(PlayerSAO *)> wore; // what they wear changed, not by their own hand (a piece broke)
	std::function<void(PlayerSAO *)> breath;
	// An inventory not on anyone (a chest's, a mod's): sent to `peer`, or everyone (PEER_ID_INEXISTENT);
	// none when it's gone. And every one that changed, to whoever sees it.
	std::function<void(Inventory *, const std::string &name, session_t peer)> detached;
	std::function<void()> detachedChanged;
	// The map as they've been sent it: a node's shape changed (loose ground), and a slot of the planet's window
	// holding another tile (its blocks, low to high corners), so what they had of it is gone.
	std::function<void(v3s16 p)> shape;
	std::function<void(int slot, v3s16 low, v3s16 high)> window;
	// What everyone near sees and hears.
	std::function<void(const ParticleParameters &)> particle;
	std::function<void(const ParticleSpawnerParameters &)> particles;             // a burst of them
	std::function<void(const Sound &)> sound;                                     // heard once, from where it's placed
	// What they may do: in creative, nothing is used up or worn.
	std::function<bool(PlayerSAO *)> creative;
	// A mod's guard on the area: why not, if it refuses; and what happened, for the mods listening.
	std::function<std::optional<std::string>(Act, PlayerSAO *, v3s16)> refuses;
	std::function<void(Act, v3s16, const std::string &block, const std::string &who)> done;
};

} // namespace engine
