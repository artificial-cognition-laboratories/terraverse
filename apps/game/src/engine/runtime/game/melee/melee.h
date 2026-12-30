// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes.h"
#include <chrono>
#include <map>
#include <random>
#include <string>

class PlayerSAO;
class ServerActiveObject;
struct PlayerHPChangeReason;
namespace engine { struct World; }
namespace forms { struct Fight; }

/*
	Fighting hand to hand (sprint 208): what a blow by hand does beyond the tool's own harm. The form says how it
	fights (forms.json's `fights`: how far it reaches, how wide it sweeps, how often it finds a gap, how much it turns
	aside held up); what it weighs is its material's. A blow lands on the head, body or legs, may be a critical one,
	takes others beside it in a sweep, and shoves by its momentum; a blunt one staggers. The place button held raises
	a weapon that guards: it takes its share of a blow from the front, and all of one it was raised just in time for,
	which staggers who struck.

	On the server's thread, under the world's lock.
*/
namespace melee {

class Melee
{
public:
	struct Opts { engine::World &world; };
	explicit Melee(Opts o) : o(o) {}

	// `who` strikes `target` with what's in their hand, `since` s after their last: it, and what a sweep takes beside
	// it. Returns the wear of it.
	u32 strike(PlayerSAO &who, ServerActiveObject &target, float since);
	// The share of a blow struck at `who` that gets by what they're holding up. Wears it, and staggers who struck if
	// it was raised in time.
	float past(PlayerSAO &who, const PlayerHPChangeReason &why);
	// Who's raised a guard or lowered one, told to everyone who sees them.
	void step();

	// How hard a blow with what `by` holds shoves, against a fist's, and for how long (s) it staggers something of
	// `kg`. (1, and 0, for one that isn't a player.)
	struct Shove { float hard = 1, staggers = 0; };
	Shove shove(ServerActiveObject &by, float kg) const;

private:
	using Clock = std::chrono::steady_clock;

	forms::Fight fightOf(PlayerSAO &who) const;
	void land(PlayerSAO &who, ServerActiveObject &on, v3f at, float share, float since, const forms::Fight &fight);

	Opts o;
	std::map<std::string, Clock::time_point> m_raised; // whose guard's up, since when
	std::mt19937 m_random{ std::random_device{}() };
};

} // namespace melee
