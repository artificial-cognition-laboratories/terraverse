// Terraverse: a creature's kind (creature.cpp, hunt.cpp): private to creatures/, the class both halves define.
#pragma once

#include "library/universe/matter/gear/gear.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/game/creatures/path.h"
#include "src/engine/runtime/game/creatures/temper.h"
#include "src/engine/runtime/game/kinds/kinds.h"
#include <json/json.h>
#include <optional>
#include <random>
#include <string>

class PlayerSAO;
struct CollisionMoveResult;

namespace creatures::detail {

constexpr float GRAVITY = 9.81f;
constexpr float WALK_FROUDE = 0.12f; // how fast it wanders: a walk, for its legs' length
constexpr float FLEE_OF_TOP = 0.75f; // how fast it runs from what hurt it, of its top speed
constexpr float FLEE_FOR = 5;        // s
constexpr float TURN = 1.6f;         // rad/s at a walk; quicker running
constexpr float ACCEL = 3;           // 1/s: how quickly it comes to the speed it wants
// how long it stands, and walks, at a time (s)
constexpr float STAND_LO = 2, STAND_HI = 7, WALK_LO = 2, WALK_HI = 7;
constexpr float LOOK_EVERY = 0.3f; // s: how often it looks about for a player
constexpr float BLOW = 0.75f;      // s: a blow, arms raised to back down
constexpr float LANDS = 0.5f;      // of a blow, when it lands
constexpr float KNOCK = 5, KNOCK_UP = 3; // m/s: how hard a blow from one a person's size knocks a player
constexpr float PUNCHED = 80;      // kg·m/s: what a punch gives it, a person's size knocked back about a metre a second
constexpr float PUNCHED_LO = 0.4f, PUNCHED_HI = 6; // m/s: the least a punch shows, and the most a small one's sent
constexpr float PUNCHED_UP = 0.35f; // of how hard it's knocked, up: a hop off its feet
constexpr float REELS = 0.35f;     // s: knocked, it doesn't steer till it's found its feet
constexpr float HARM = 3;          // hp a blow from one a person's size takes
// the kinds of harm in it, as shares
constexpr gear::Harm CLAWS{ 0.4f, 0, 0.6f }, HORNS{ 0, 0.6f, 0.4f }, TEETH{ 0.2f, 0.6f, 0.2f }, HOOVES{ 0, 0, 1 };
constexpr float AIM = 0.6f;
constexpr float LEAVES = 96;       // m: one found wild goes with no player nearer than this
constexpr int BREAKS_IN = 3;       // blows a block in its way takes, driven to break it
constexpr float ARRIVED = 0.6f;    // m: near enough a place it was sent to
constexpr float CALL_LO = 8, CALL_HI = 25;    // s between its calls, about its business
constexpr float CALL_CHASING = 0.3f;         // of that, after a player
constexpr float HEARD_PER_M = 40;            // m it's heard within, for each metre of its height (at least 16)
constexpr float CHECK_EVERY = 5;   // s        // radians: it strikes only at what's about ahead of it

enum class Doing { Stand, Wander, Flee, Chase };

// Its health: by its size (a crow two, a deer about ten, a horse a dozen and more).
u16 healthOf(float kg);
float wrapped(float radians);

class Creature : public EntityKind
{
public:
	void activate(EntitySAO &self, const std::string &state, u32) override;

	void step(EntitySAO &self, float dt, const CollisionMoveResult *moved) override;

	bool punch(EntitySAO &self, ServerActiveObject *puncher) override;

	std::string state(const EntitySAO &self) const override;

	void setGoal(const Goal &goal)
	{
		m_goal = goal;
		m_hits = 0;
		if (goal.kind == Goal::Kind::Free) {
			m_doing = Doing::Stand;
			m_target = 0;
		}
	}

	const std::string &species() const { return m_species; }
	const Json::Value &genes() const { return m_genes; }

	// Shorn by a player holding shears (sprint 204), if it has a fleece: it falls, and it isn't hurt. False: not that.
	bool shorn(EntitySAO &self, ServerActiveObject *by);

	void hurt(EntitySAO &self, s32 was, const PlayerHPChangeReason &why) override;

	bool flesh() const override { return true; }
	void staggered(float seconds) override;

private:
	static constexpr float PI_F = 3.14159265f;

	// What it does about players: looks about for one now and then; goes after one seen, and strikes it in reach.
	void hunt(EntitySAO &self, float dt);

	// What a mod's goal has it do this step, before hunting: where it heads, and striking what's in its way.
	void driven(EntitySAO &self, float dt, const CollisionMoveResult *moved);

	// Knocked back along `away` (and up a little), as hard as a punch moves its weight, × `by`.
	void knocked(EntitySAO &self, v3f away, float by);

	// A sound of its own (the sound store's `event`/<its species>: call, hurt, death, attack), from its head.
	void voice(EntitySAO &self, const char *event);

	// One found wild goes once no player's near it: the world keeps what's about its players, not all it's made.
	bool gone(EntitySAO &self, float dt);

	// The nearest player in sight within `metres`, its eyes to theirs.
	PlayerSAO *seen(EntitySAO &self, float metres);

	// A blow landing on `target`: a player is knocked back, away from it, and up a little, and hurt by its
	// weight (sprint 185: a person-sized one about three, of a player's twenty).
	void strike(EntitySAO &self, ServerActiveObject &target, v3f to);

	float between(float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(m_random); }

	std::string m_species; // its name ("fauna:deer")
	uint32_t m_seed = 0;   // which one of them it is
	float m_walk = 0, m_run = 0, m_chase = 0; // m/s
	float m_closing = 0;  // m/s: how fast it's coming on, chasing (none in reach)
	float m_height = 1, m_reach = 1, m_knock = 0; // m; m; m/s
	float m_mass = 1;     // kg
	float m_reeling = 0;  // s left knocked back, not steering
	float m_call = 0;     // s till it calls
	s32 m_harm = 1;       // hp a blow takes
	gear::Harm m_by = HOOVES; // the kinds of it
	Temper m_temper = Temper::Shy;
	u16 m_target = 0;     // the object it's after (0: none)
	float m_since_seen = 0, m_look = 0, m_cool = 0; // s
	float m_blow = -1;    // s into a blow (−1: none)
	bool m_wild = false;  // found wild (spawn.h), not hatched from an egg
	bool m_made = false;  // a mod's game put it here: it leaves nothing (drops.h)
	float m_check = 0;    // s till it looks whether a player's near
	float m_heading = 0, m_want = 0; // radians: 0 along +z, a quarter turn +x
	Doing m_doing = Doing::Stand;
	float m_for = 0;          // s left of what it's doing
	float m_turning_away = 0; // s: turned from what it walked into, it doesn't turn again at once
	std::optional<u16> m_saved_hp;
	std::optional<u16> m_health; // a mod's fullest for it, over its size's (a boss); none for its size's
	std::mt19937 m_random;
	u32 m_fleece = 0;      // game minutes (crops::Crops::now) its fleece is grown back at; 0: it has it
	Goal m_goal;           // a mod's (sprint 185): Free, it's itself
	Path m_path;           // its way to the goal
	float m_top = 0;       // m/s: its top speed, which a goal's pace is a share of
	int m_hits = 0;        // blows on the block in its way
	Json::Value m_genes;   // a mod's genes for it, over its species'; null for none
};


} // namespace creatures::detail
