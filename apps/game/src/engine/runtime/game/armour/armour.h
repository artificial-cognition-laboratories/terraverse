// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

class PlayerSAO;
struct PlayerHPChangeReason;
namespace engine { struct World; }

/*
	Armour, worn (sprint 205): what a player's pieces make of a blow, and what they weigh. What each stops is its
	definition's (gear::Armour, from its construction and material). A shot's stopped by what's on the part it struck; a
	blow that could have landed anywhere, by all of it, each piece as much as it covers, so a bare head tells.
*/
namespace armour {

// What of a blow's `harm` gets through what they wear, which is worn by it.
[[nodiscard]] float through(engine::World &world, PlayerSAO &who, float harm, const PlayerHPChangeReason &why);
// How fast they walk under what they wear, of how they would without: 1 with nothing on, or in creative.
float pace(const engine::World &world, PlayerSAO &who);

} // namespace armour
