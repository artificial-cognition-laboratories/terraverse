// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <string_view>

class ServerActiveObject;
struct PlayerHPChangeReason;

/*
	A player's stats (sprint 196): what a mod has made of them, applied by the engine where each lives. Every blow
	struck is scaled once, as health is set (PlayerSAO::setHP, EntitySAO::setHP), before armour (runtime/game/armour): by its striker's `dealt` of its
	element if a player struck it (a melee blow with an imbued blade adding its element's harm), then by `taken` of that element if it lands on a player. Their most health and
	how fast they walk are the player's own properties, set by whoever sets these (modapi/stats).

	Plain state, by account name; read and written under the world's lock, on the server's thread.
*/
namespace stats {

// What a blow is made of: Physical for a fist, a blade, a shot; the rest a spell's (or an imbued blade's).
enum class Element : u8 { Physical, Cold, Fire, Storm, Count };
inline constexpr std::array<std::string_view, (size_t)Element::Count> ELEMENTS = { "physical", "cold", "fire", "storm" };
// By name ("" is physical); none for a name that isn't one.
std::optional<Element> element(std::string_view name);

struct Stats
{
	std::array<float, (size_t)Element::Count> dealt{ 1, 1, 1, 1 }; // × what they strike with, by element
	std::array<float, (size_t)Element::Count> taken{ 1, 1, 1, 1 }; // × what strikes them (armour, wards)
	// blows by hand (sprint 208): how much oftener one's critical than its weapon has it (0..1), and how much harder
	// that lands (added to × melee's own)
	float crit_chance = 0, crit_harm = 0;
};

// A blade imbued (sprint 196): each melee blow struck with it also does `harm` of its element.
struct Imbue
{
	Element element = Element::Fire;
	float harm = 0;
};

class Table
{
public:
	// What each imbued item adds (its definition's), set as the mods load.
	void imbued(std::map<std::string, Imbue> items);
	void set(const std::string &player, const Stats &s);
	void forget(const std::string &player);
	const Stats &of(const std::string &player) const;

	// What a blow meant to take `harm` does, by who struck it and who it lands on: `body` a blow's own, which armour
	// may stop, `element` a spell's or an imbued blade's, which it doesn't.
	struct Blow
	{
		float body = 0, element = 0;
	};
	Blow blow(ServerActiveObject &to, float harm, const PlayerHPChangeReason &why) const;
	// Health is whole: what it takes. One that lands always takes something: nobody's untouchable.
	static s32 taken(float harm) { return std::max<s32>(1, (s32)std::lround(harm)); }

private:
	std::map<std::string, Stats> m_stats;
	std::map<std::string, Imbue> m_imbued;
};

} // namespace stats
