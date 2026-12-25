// Terraverse: something dropped, lying where it fell to be picked up with F, merging with
// others of its kind lying close (sprint 119: was builtin's item_entity.lua). spawnItem
// (kinds.h) drops one.
#pragma once

#include <memory>
#include <string>

class EntityKind;
class EntitySAO;
class PlayerSAO;
class ServerEnvironment;

namespace dropped {

// Its entity's name, as worlds have saved it since Luanti.
constexpr char KIND[] = "__builtin:item";

// One, for an entity of that name to be.
std::unique_ptr<EntityKind> make();

// What `obj` is, if it's something dropped: its item string. None for anything else.
const std::string *itemOf(EntitySAO &obj);

// How far round a player's feet F held reaches (nodes).
constexpr float GATHER = 2;

// F held (gather.cpp): everything dropped within GATHER of `who`'s feet taken, as F on each would. How many were.
int gather(ServerEnvironment &env, PlayerSAO &who);

} // namespace dropped
