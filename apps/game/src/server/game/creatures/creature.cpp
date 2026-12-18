// Terraverse: a creature in the world (creatures.h): where it goes. It stands a while, wanders off a few
// strides, stands again; what it does about a player, or being hurt, is its temper's (temper.h): it runs, or goes
// after them and strikes. How it moves its legs is each client's (the
// fauna library's Walker, from where it goes and how fast).
#include "src/server/game/creatures/creatures.h"
#include "src/server/game/kinds.h"
#include "src/server/game/kinds_state.h"
#include "src/server/game/creatures/path.h"
#include "src/server/game/interact.h"

#include "library/universe/entities/fauna/faunagen/faunagen.h"
#include "src/server/app/server.h"
#include "src/server/players/player_sao.h"
#include "src/shared/game/objects/remoteplayer.h"
#include "src/server/world/state/environment/serverenvironment.h"
#include "src/server/world/terra.h"
#include "src/server/world/state/objects/entity_sao.h"
#include "src/shared/game/objects/collision.h"
#include "src/shared/platform/system/log.h"
#include <json/json.h>
#include <algorithm>
#include <cmath>
#include <random>

namespace creatures {

namespace {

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
constexpr float HARM = 3;          // hp a blow from one a person's size takes
constexpr float AIM = 0.6f;
constexpr float LEAVES = 96;       // m: one found wild goes with no player nearer than this
constexpr float DRIVEN = 0.9f;     // of its top speed, how fast a mod's goal has it go, whatever its temper
constexpr int BREAKS_IN = 3;       // blows a block in its way takes, driven to break it
constexpr float ARRIVED = 0.6f;    // m: near enough a place it was sent to
constexpr float CHECK_EVERY = 5;   // s        // radians: it strikes only at what's about ahead of it

enum class Doing { Stand, Wander, Flee, Chase };

// Its health: by its size (a crow two, a deer about ten, a horse a dozen and more).
u16 healthOf(float kg);
float wrapped(float radians);

class Creature : public EntityKind
{
public:
	void activate(EntitySAO &self, const std::string &state, u32) override
	{
		const Json::Value v = kinds::parse(state);
		m_species = v["species"].asString();
		m_seed = v["seed"].asUInt();
		const Creatures *all = self.getEnv()->getServer()->terra().creatures.get();
		const Species *species = all ? all->species(m_species) : nullptr;
		if (!species) {
			// (a world's creature of a species no mod declares now)
			warningstream << "creatures: one goes: there's no species \"" << m_species << "\"" << std::endl;
			self.markForRemoval();
			return;
		}
		Specimen body = Creatures::body(species->body, m_seed);
		// a mod's, bred: its own genes, each within its plan's range
		if (v["genes"].isObject()) {
			const fauna::PlanRow &row = fauna::row(body.creature.plan);
			for (size_t i = 0; i < row.genes.size(); i++)
				if (const Json::Value &g = v["genes"][row.genes[i].id]; g.isNumeric())
					body.creature.genes[i] = std::clamp(g.asFloat(), row.genes[i].lo, row.genes[i].hi);
			m_genes = v["genes"];
		}
		m_temper = species->temper;
		const fauna::Rig rig = fauna::rig(specimen::creature(body));
		m_walk = std::sqrt(WALK_FROUDE * GRAVITY * rig.hip);
		m_run = FLEE_OF_TOP * fauna::gait::top(rig);
		m_chase = temperRow(m_temper).chase * fauna::gait::top(rig);
		m_driven = DRIVEN * fauna::gait::top(rig);
		m_height = rig.height;
		// how far its blow reaches: its arms, from its middle; one without arms bites, from the end of its body
		m_reach = rig.arms.empty() ? 0.6f * rig.height + 0.3f
				: rig.bones[size_t(rig.arms[0].upper)].length + rig.bones[size_t(rig.arms[0].lower)].length + 0.35f;
		m_knock = KNOCK * std::clamp(std::cbrt(rig.mass / 70), 0.4f, 1.8f);
		m_harm = (s32)std::clamp(std::lround(HARM * std::cbrt(rig.mass / 70)), 1L, 12L);
		m_heading = v["heading"].asFloat();
		m_wild = v["wild"].asBool();
		if (v.isMember("hp"))
			m_saved_hp = (u16)v["hp"].asUInt();
		m_random.seed(m_seed ^ (u32)std::random_device()());
		m_for = between(0, STAND_HI);

		ObjectProperties &p = *self.accessObjectProperties();
		p.visual = OBJECTVISUAL_CREATURE;
		p.creature = specimen::line(body);
		p.physical = true;
		p.collideWithObjects = true;
		p.static_save = true;
		p.pointable = PointabilityType::POINTABLE;
		// a box round it standing, its feet at the bottom: about as wide as it's deep at the middle
		const float half = std::clamp(rig.height * 0.3f, 0.08f, 0.6f);
		const float tall = std::max(rig.height * 1.15f, 0.15f);
		p.collisionbox = aabb3f(-half, 0, -half, half, tall, half);
		p.selectionbox = p.collisionbox;
		p.stepheight = (rig.hip > 0.4f ? 1.05f : 0.55f) * BS; // a deer steps up a block, a crow half
		p.hp_max = healthOf(rig.mass);
		self.setArmorGroups({ { "fleshy", 100 } });
		self.setAcceleration(v3f(0, -kinds::gravity(), 0));
		self.setRotation(v3f(0, m_heading * core::RADTODEG, 0));
	}

	void step(EntitySAO &self, float dt, const CollisionMoveResult *moved) override
	{
		if (m_saved_hp) { // (activate's health is its fullest: what it had is set once it's here)
			self.setHP(std::min(*m_saved_hp, self.properties().hp_max), PlayerHPChangeReason(PlayerHPChangeReason::SET_HP));
			m_saved_hp.reset();
		}
		if (gone(self, dt))
			return;
		if (m_goal.kind != Goal::Kind::Free)
			driven(self, dt, moved);
		hunt(self, dt);
		m_for -= dt;
		if (m_for <= 0 && m_doing != Doing::Chase && m_goal.kind == Goal::Kind::Free) {
			// stood long enough, it walks somewhere about ahead; walked, or done running, it stands
			if (m_doing == Doing::Stand) {
				m_doing = Doing::Wander;
				m_want = wrapped(m_heading + between(-1.6f, 1.6f));
				m_for = between(WALK_LO, WALK_HI);
			} else {
				m_doing = Doing::Stand;
				m_for = between(STAND_LO, STAND_HI);
			}
		}
		// walked into what it can't step up: it turns away
		if (m_doing != Doing::Stand && moved && moved->collides && !m_turning_away && m_goal.kind == Goal::Kind::Free) {
			for (const CollisionInfo &c : moved->collisions)
				if (c.axis != COLLISION_AXIS_Y) {
					m_want = wrapped(m_heading + PI_F * between(0.6f, 1.4f) * (between(0, 1) < 0.5f ? -1 : 1));
					m_turning_away = 1;
					break;
				}
		}
		m_turning_away = std::max(0.0f, m_turning_away - dt);

		const float wander = m_goal.kind == Goal::Kind::Go ? m_driven : m_walk;
		const float speed = m_doing == Doing::Flee ? m_run : m_doing == Doing::Wander ? wander : m_doing == Doing::Chase ? m_closing : 0;
		if (speed > 0 || m_doing == Doing::Chase) {
			const float turn = TURN * (m_doing == Doing::Stand || m_doing == Doing::Wander ? 1 : 2) * dt;
			m_heading = wrapped(m_heading + std::clamp(wrapped(m_want - m_heading), -turn, turn));
		}
		const v3f ahead(std::sin(m_heading), 0, std::cos(m_heading));
		// it can't turn on the spot at a run: it slows into a sharp turn
		const float into = std::max(0.3f, std::cos(wrapped(m_want - m_heading)));
		const v3f want = ahead * (speed * (speed > 0 ? into : 0) * BS);
		v3f vel = self.getVelocity();
		const float ease = 1 - std::exp(-dt * ACCEL);
		vel.X += (want.X - vel.X) * ease;
		vel.Z += (want.Z - vel.Z) * ease;
		self.setVelocity(vel);
		self.setRotation(v3f(0, m_heading * core::RADTODEG, 0));
	}

	bool punch(EntitySAO &self, ServerActiveObject *puncher) override
	{
		// the hurt itself is the engine's (by the tool, against its flesh); what it does about it, its temper's
		const TemperRow &temper = temperRow(m_temper);
		if (temper.fights && puncher && puncher->getType() == ACTIVEOBJECT_TYPE_PLAYER) {
			m_target = puncher->getId();
			m_since_seen = 0;
			m_doing = Doing::Chase;
			return false;
		}
		if (!temper.flees)
			return false;
		// it runs from what hurt it
		if (puncher) {
			const v3f away = self.getBasePosition() - puncher->getBasePosition();
			m_want = std::atan2(away.X, away.Z);
		} else {
			m_want = wrapped(m_heading + PI_F);
		}
		m_doing = Doing::Flee;
		m_for = FLEE_FOR;
		return false;
	}

	std::string state(const EntitySAO &self) const override
	{
		Json::Value v;
		v["species"] = m_species;
		v["seed"] = m_seed;
		v["heading"] = m_heading;
		v["hp"] = self.getHP();
		if (m_wild)
			v["wild"] = true;
		if (!m_genes.isNull())
			v["genes"] = m_genes;
		return kinds::write(v);
	}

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

	void hurt(EntitySAO &self, s32 was, const PlayerHPChangeReason &why) override
	{
		ServerActiveObject *by = why.object;
		const Creatures *all = self.getEnv()->getServer()->terra().creatures.get();
		if (!all)
			return;
		const u16 who = by ? by->getId() : 0;
		if (self.getHP() < was && all->heard.hurt)
			all->heard.hurt(self.getId(), self.getHP(), was - (s32)self.getHP(), who, why.part);
		if (self.getHP() == 0 && all->heard.died)
			all->heard.died(self.getId(), who);
	}

private:
	static constexpr float PI_F = 3.14159265f;

	// What it does about players: looks about for one now and then; goes after one seen, and strikes it in reach.
	void hunt(EntitySAO &self, float dt)
	{
		const TemperRow &temper = temperRow(m_temper);
		if (temper.sees <= 0 && m_doing != Doing::Chase)
			return; // (one that doesn't look for players goes after one only once it's been hurt)
		ServerEnvironment *env = self.getEnv();
		m_cool = std::max(0.0f, m_cool - dt);
		m_look -= dt;
		if (temper.sees > 0 && m_look <= 0) {
			m_look = LOOK_EVERY;
			if (PlayerSAO *p = seen(self, temper.sees)) {
				m_target = p->getId();
				m_since_seen = 0;
				m_doing = Doing::Chase;
			}
		}
		if (m_doing != Doing::Chase)
			return;
		m_since_seen = m_goal.kind == Goal::Kind::Chase ? 0 : m_since_seen + dt;
		ServerActiveObject *target = m_target ? env->getActiveObject(m_target) : nullptr;
		if (!target || target->isGone() || m_since_seen > temper.remembers) {
			// lost: it stands a moment, then wanders again
			m_target = 0;
			m_doing = Doing::Stand;
			m_for = between(STAND_LO, STAND_HI) * 0.5f;
			m_closing = 0;
			return;
		}
		const v3f to = target->getBasePosition() - self.getBasePosition();
		const float far = std::hypot(to.X, to.Z) / BS;
		m_want = std::atan2(to.X, to.Z);
		const bool reached = far < m_reach;
		// it comes on till it's in reach, then stands and strikes; driven, by the way there
		if (m_goal.kind == Goal::Kind::Chase && !reached) {
			const v3f next = m_path.toward(*env, self.getBasePosition(), target->getBasePosition(), dt) - self.getBasePosition();
			m_want = std::atan2(next.X, next.Z);
		}
		m_closing = reached ? 0 : m_goal.kind == Goal::Kind::Chase ? m_driven : m_chase;
		if (reached && m_blow < 0 && m_cool <= 0 && std::fabs(wrapped(m_want - m_heading)) < AIM) {
			m_blow = 0;
			m_cool = temper.every;
			// (the blow rides the object's animation: a creature has no mesh to animate, and its client poses it)
			scene::TrackAnimSpec blow;
			blow.setFrameRange(0, 1);
			blow.fps = 1 / BLOW;
			blow.loop = false;
			self.setAnimation(scene::TrackId(u16(0)), blow);
		}
		if (m_blow >= 0) {
			const float was = m_blow;
			m_blow += dt;
			if (was < LANDS * BLOW && m_blow >= LANDS * BLOW && far < m_reach * 1.3f)
				strike(self, *target, to);
			if (m_blow >= BLOW)
				m_blow = -1;
		}
	}

	// What a mod's goal has it do this step, before hunting: where it heads, and striking what's in its way.
	void driven(EntitySAO &self, float dt, const CollisionMoveResult *moved)
	{
		ServerEnvironment &env = *self.getEnv();
		if (m_goal.kind == Goal::Kind::Chase) {
			m_target = m_goal.target;
			m_doing = Doing::Chase;
		} else if (m_goal.kind == Goal::Kind::Hold) {
			m_doing = Doing::Stand;
		} else if (m_goal.kind == Goal::Kind::Go) {
			const v3f at = self.getBasePosition();
			if (std::hypot(m_goal.to.X - at.X, m_goal.to.Z - at.Z) < ARRIVED * BS) {
				m_goal.kind = Goal::Kind::Hold;
				m_doing = Doing::Stand;
			} else {
				const v3f next = m_path.toward(env, at, m_goal.to, dt) - at;
				m_want = std::atan2(next.X, next.Z);
				m_doing = Doing::Wander;
			}
		}
		if (!m_goal.breaks || !moved || !moved->collides)
			return;
		// into a block it means to break: a blow at a time, each a cool-down apart, till it gives
		m_cool = std::max(0.0f, m_cool - dt);
		for (const CollisionInfo &c : moved->collisions) {
			if (c.type != COLLISION_NODE || c.axis == COLLISION_AXIS_Y || m_cool > 0)
				continue;
			m_cool = std::max(temperRow(m_temper).every, 1.0f);
			if (++m_hits < BREAKS_IN)
				break;
			m_hits = 0;
			Server *server = env.getServer();
			const std::string block = server->getNodeDefManager()->get(env.getMap().getNode(c.node_p)).name;
			if (interact::dig(server, nullptr, c.node_p))
				if (const Creatures *all = server->terra().creatures.get(); all && all->heard.broke)
					all->heard.broke(self.getId(), c.node_p, block);
			break;
		}
	}

	// One found wild goes once no player's near it: the world keeps what's about its players, not all it's made.
	bool gone(EntitySAO &self, float dt)
	{
		if (!m_wild)
			return false;
		m_check -= dt;
		if (m_check > 0)
			return false;
		m_check = CHECK_EVERY;
		for (RemotePlayer *player : self.getEnv()->getPlayers())
			if (PlayerSAO *p = player->getPlayerSAO())
				if (p->getBasePosition().getDistanceFrom(self.getBasePosition()) < LEAVES * BS)
					return false;
		self.markForRemoval();
		return true;
	}

	// The nearest player in sight within `metres`, its eyes to theirs.
	PlayerSAO *seen(EntitySAO &self, float metres)
	{
		ServerEnvironment *env = self.getEnv();
		const v3f eyes = self.getBasePosition() + v3f(0, m_height * 0.9f * BS, 0);
		PlayerSAO *best = nullptr;
		float nearest = metres * BS;
		for (RemotePlayer *player : env->getPlayers()) {
			PlayerSAO *p = player->getPlayerSAO();
			if (!p || p->isGone())
				continue;
			const float d = p->getBasePosition().getDistanceFrom(self.getBasePosition());
			if (d < nearest && env->line_of_sight(eyes, p->getEyePosition())) {
				nearest = d;
				best = p;
			}
		}
		return best;
	}

	// A blow landing on `target`: a player is knocked back, away from it, and up a little, and hurt by its
	// weight (sprint 185: a person-sized one about three, of a player's twenty).
	void strike(EntitySAO &self, ServerActiveObject &target, v3f to)
	{
		if (target.getType() != ACTIVEOBJECT_TYPE_PLAYER)
			return;
		PlayerSAO &p = static_cast<PlayerSAO &>(target);
		PlayerHPChangeReason why(PlayerHPChangeReason::PLAYER_PUNCH, &self);
		p.setHP((s32)p.getHP() - m_harm, why);
		const float flat = std::max(std::hypot(to.X, to.Z), 1e-3f);
		const v3f knock = v3f(to.X / flat * m_knock, KNOCK_UP, to.Z / flat * m_knock) * BS;
		self.getEnv()->getServer()->SendPlayerSpeed(p.getPeerID(), knock);
	}

	float between(float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(m_random); }

	std::string m_species; // its name ("fauna:deer")
	uint32_t m_seed = 0;   // which one of them it is
	float m_walk = 0, m_run = 0, m_chase = 0; // m/s
	float m_closing = 0;  // m/s: how fast it's coming on, chasing (none in reach)
	float m_height = 1, m_reach = 1, m_knock = 0; // m; m; m/s
	s32 m_harm = 1;       // hp a blow takes
	Temper m_temper = Temper::Shy;
	u16 m_target = 0;     // the object it's after (0: none)
	float m_since_seen = 0, m_look = 0, m_cool = 0; // s
	float m_blow = -1;    // s into a blow (−1: none)
	bool m_wild = false;  // found wild (spawn.h), not hatched from an egg
	float m_check = 0;    // s till it looks whether a player's near
	float m_heading = 0, m_want = 0; // radians: 0 along +z, a quarter turn +x
	Doing m_doing = Doing::Stand;
	float m_for = 0;          // s left of what it's doing
	float m_turning_away = 0; // s: turned from what it walked into, it doesn't turn again at once
	std::optional<u16> m_saved_hp;
	std::mt19937 m_random;
	Goal m_goal;           // a mod's (sprint 185): Free, it's itself
	Path m_path;           // its way to the goal
	float m_driven = 0;    // m/s: how fast a goal has it go
	int m_hits = 0;        // blows on the block in its way
	Json::Value m_genes;   // a mod's genes for it, over its species'; null for none
};

u16 healthOf(float kg)
{
	return (u16)std::clamp(std::lround(2 * std::cbrt(std::max(kg, 0.0f))), 2L, 40L);
}

float wrapped(float radians)
{
	return std::remainder(radians, 2 * 3.14159265f);
}

} // namespace

std::unique_ptr<EntityKind> make()
{
	return std::make_unique<Creature>();
}

bool drive(EntitySAO &self, const Goal &goal)
{
	Creature *c = dynamic_cast<Creature *>(self.kind());
	if (!c)
		return false;
	c->setGoal(goal);
	return true;
}

std::optional<std::string> speciesOf(EntitySAO &self)
{
	const Creature *c = dynamic_cast<Creature *>(self.kind());
	return c ? std::optional<std::string>(c->species()) : std::nullopt;
}

std::optional<std::map<std::string, float>> genesOf(EntitySAO &self)
{
	const Creature *c = dynamic_cast<Creature *>(self.kind());
	if (!c)
		return std::nullopt;
	const Creatures *all = self.getEnv()->getServer()->terra().creatures.get();
	const Species *species = all ? all->species(c->species()) : nullptr;
	if (!species)
		return std::nullopt;
	// what its body was made from: the species' individual, each gene a mod gave it over that
	const Specimen body = Creatures::body(species->body, 0);
	const fauna::PlanRow &row = fauna::row(body.creature.plan);
	std::map<std::string, float> out;
	for (size_t i = 0; i < row.genes.size(); i++) {
		const Json::Value &g = c->genes()[row.genes[i].id];
		out[row.genes[i].id] = g.isNumeric() ? std::clamp(g.asFloat(), row.genes[i].lo, row.genes[i].hi) : body.creature.genes[i];
	}
	return out;
}

} // namespace creatures
