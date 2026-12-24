// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <optional>
#include <string>

/*
	What a spell is (sprint 184), as a mod declares it on an item (ItemDef.spell): the numbers the engine's casting
	runs on. SI units: m, m/s, K, s. What it plays is an effect's name (content.effects).
*/
namespace magic {

enum class Kind
{
	Nova, // all round the caster
	Slam, // a half circle before them, on the ground
	Bolt,  // flies where they aim till it strikes, and lands as a nova
	Chain, // lightning: the body nearest their aim, then `count` jumps on, each within `reach`
	Line,  // `count` novas marching along their aim, one each `every` s
	Fall,  // a bolt dropped from `height` over where they aim: a meteor
	Storm, // `count` falls, one each `every` s, spread `spread` round where they aim
};

struct Spell
{
	Kind kind = Kind::Nova;
	std::string effect;
	std::optional<std::string> impact; // a bolt's, where it lands
	std::optional<std::string> sound;  // the media it plays cast, from the caster; none: silent
	std::optional<std::string> hit;    // the media it plays where it lands (a nova, each of a line's); none: silent
	float reach = 1;                   // m
	float range = 60;                  // a bolt's m
	float speed = 30;                  // a bolt's m/s
	std::optional<float> temperature;  // K what it brings what it reaches to
	float harm = 0;
	std::string element = ""; // stats::ELEMENTS ("" or "physical": a blow; "cold", "fire", "storm")
	float push = 0;                    // m/s
	float cooldown = 1;                // s
	int count = 1;
	float every = 0.1f;  // s
	float spread = 0;    // m
	float height = 30;   // m
	// a bolt's (sprint 196): `count` loosed at once fanned over `fan` degrees; turning toward the nearest body ahead
	// at up to `homing` degrees a second; passing through `pierce` bodies (each struck as it passes) before it lands
	float fan = 0;
	float homing = 0;
	int pierce = 0;
};

} // namespace magic
