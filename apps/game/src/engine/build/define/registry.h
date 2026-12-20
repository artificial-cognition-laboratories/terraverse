// Terraverse: what the world's made of, registered natively (sprint 119). The engine's
// own blocks and items are data (assets/world/*.json) and what the matter table says
// (a block of every substance); a TypeScript mod's blocks join them. Registered before
// the world starts, so the node definitions sent to players, the generator, the world's
// matter and machines all see one set.
#pragma once

#include <string>

namespace Json { class Value; }

namespace engine { struct World; }
namespace engine { struct Content; }

// The engine's own: the hand, the world's blocks and soils, the matter's, the planet's,
// their aliases; and where the world's generated, its biomes. Throws
// BaseException naming what's wrong in the data.
void registerContent(engine::World &world);

// A block from its definition (as defs::block reads it), as a node and its item. Throws
// BaseException if it can't be read, is already registered, or there's no room.
void addBlock(engine::World &world, const std::string &name, const Json::Value &def);

// The text of one of the engine's world data files (<share>/world/<file>).
std::string worldData(const std::string &share, const std::string &file);
// TEMP(2026-12-20): from the share directory's global, for callers not handed a world yet.
std::string worldData(const std::string &file);
