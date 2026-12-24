// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/people.h"
#include "library/platform/base/irr_v3d.h"
#include "src/engine/runtime/game/magic/spell.h"
#include <json/json.h>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

class PlayerSAO;
class RemotePlayer;
namespace engine { struct World; }
namespace effects_played { class Played; }

namespace magic {

// What mods are told of a player's casting (server/runtime/mods/modapi/spells.h, sprint 195).
struct Heard
{
	std::function<void(const std::string &player, const std::string &item)> cast;
	// a cast stopped by a lock: why, to show them
	std::function<void(const std::string &player, const std::string &reason)> refused;
};

/*
	Spells in the world (sprint 184; the client's half is client/world/magic): an item's spell cast by its holder
	("magic.cast", with their aim), at most once each cooldown. A nova and a slam land at once about the caster; a
	bolt flies, stepped here, till it strikes a block or a body or goes its range, and lands there. Where one lands,
	what it reaches is brought to its temperature (the world's matter does the rest: water freezes, wood catches),
	and each body in reach, not the caster, is harmed and thrown. What's seen is the effects it names, played to
	everyone near (effects_played). Positions in nodes.

	The server thread.
*/
class Magic
{
public:
	struct Opts
	{
		engine::World &world;
		effects_played::Played &played;
		std::map<std::string, Spell> spells; // by item
		Heard heard = {};
	};
	// Throws BaseException for a spell naming an effect no mod declared.
	static std::unique_ptr<Magic> boot(Opts o);

	// A UI event: true if it was magic's.
	bool answer(PlayerSAO &who, const std::string &name, const Json::Value &payload);
	// `player` may not cast `item`, for `reason` (shown them when they try); "" lets them again. A mod's policy:
	// mana, a silence. False if `item` isn't a spell.
	bool lock(const std::string &player, const std::string &item, const std::string &reason);
	// Bolts on by `dtime`.
	void step(float dtime);
	// Every spell, for the client: UI value "magic".
	void tell(RemotePlayer *player) const;
	// `item`'s spell landing at `at`, going `dir`, cast by no one: what it does there (a check's probe asks).
	// False if it isn't a spell.
	bool strike(const std::string &item, v3f at, v3f dir);
	// `item`'s spell cast by no one standing at `feet`, their eye at `eye`, aiming `aim`: as a player would (a check's
	// probe asks). False if it isn't a spell.
	bool cast(const std::string &item, v3f feet, v3f eye, v3f aim);
	// Bolts in flight and what's put off: none once every cast has landed.
	size_t busy() const { return m_bolts.size() + m_later.size(); }
	const std::map<std::string, Spell> &spells() const { return o.spells; }

private:
	explicit Magic(Opts o) : o(std::move(o)) {}
	void cast(PlayerSAO &who, v3f aim, std::optional<v3f> from); // from: the staff's tip as their client draws it (arms/muzzle.h)
	// What casting `s` does, from someone at `feet` looking from `eye` along `aim`.
	void fire(const Spell &s, v3f feet, v3f eye, v3f aim, u16 caster, std::optional<v3f> from = std::nullopt);
	// A bolt (or a fall) let fly from `from` along `dir`.
	void loose(const Spell &s, v3f from, v3f dir, u16 caster);
	// Lightning from `from`: the body nearest the aim, then each next within reach.
	void chain(const Spell &s, v3f from, v3f aim, u16 caster);
	// One arc of it, its effect stretched from `from` to `to`.
	void arc(const Spell &s, v3f from, v3f to);
	// It lands at `at`, going `dir`: what it reaches is heated or chilled, hurt and thrown.
	void land(const Spell &s, v3f at, v3f dir, u16 caster);

	struct Bolt
	{
		const Spell *spell;
		v3f at, dir;
		float flown = 0; // m
		u16 caster;
		float speed;     // m/s
		uint32_t effect;
		std::vector<u16> past = {}; // the bodies it's passed through (a piercing bolt's)
		float told = 0;             // s since its clients were last told where it is (a homing one's)
	};
	// A homing bolt turned toward what it seeks, its clients told now and then.
	void steer(Bolt &b, float dtime);
	// What's put off: a line's nova, a storm's fall
	struct Later
	{
		double when;
		const Spell *spell;
		v3f at, dir;
		u16 caster;
		enum class What { Line, Fall } what;
	};

	Opts o;
	// by player, then item: when each may be cast again, by the clock (sprint 189: the step's time ran slow when the
	// server lagged, and a cast the client allowed was refused)
	std::map<std::string, std::map<std::string, std::chrono::steady_clock::time_point>> m_ready;
	std::map<std::string, std::map<std::string, std::string>> m_locked; // by player, then item: why
	std::vector<Bolt> m_bolts;
	std::vector<Later> m_later;
	double m_now = 0;
};

} // namespace magic
