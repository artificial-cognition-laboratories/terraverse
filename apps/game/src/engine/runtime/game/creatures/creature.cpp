// Terraverse: a creature in the world (creatures.h): where it goes. It stands a while, wanders off a few
// strides, stands again; what it does about a player, or being hurt, is its temper's (temper.h): it runs, or goes
// after them and strikes. How it moves its legs is each client's (the
// fauna library's Walker, from where it goes and how fast).
#include "src/engine/runtime/game/creatures/creature.h"
#include "src/engine/runtime/game/kinds/kinds.h"
#include "src/engine/runtime/game/people.h"
#include "src/engine/runtime/game/kinds/kinds_state.h"

#include "library/universe/entities/fauna/faunagen/faunagen.h"
#include "src/engine/engine.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/game/crops/crops.h"
#include "src/engine/runtime/game/wear/wear.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/objects/collision.h"
#include "src/engine/platform/system/log.h"
#include <json/json.h>
#include <algorithm>
#include <cmath>
#include <random>

namespace creatures {

namespace detail {

namespace {
constexpr float DAY = 24 * 60; // game minutes
// Whether what it wields is of a form ("shears", "knife").
bool holds(ServerActiveObject &who, const char *form);
} // namespace

void Creature::activate(EntitySAO &self, const std::string &state, u32)
{
	const Json::Value v = kinds::parse(state);
	m_species = v["species"].asString();
	m_seed = v["seed"].asUInt();
	const Creatures *all = self.getEnv()->world().terra->creatures.get();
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
	body.temper = temperRow(m_temper).id;
	const fauna::Rig rig = fauna::rig(specimen::creature(body));
	m_walk = std::sqrt(WALK_FROUDE * GRAVITY * rig.hip);
	m_run = FLEE_OF_TOP * fauna::gait::top(rig);
	m_chase = temperRow(m_temper).chase * fauna::gait::top(rig);
	m_top = fauna::gait::top(rig);
	m_height = rig.height;
	m_mass = std::max(rig.mass, 0.1f);
	// how far its blow reaches: its arms, from its middle; one without arms bites, from the end of its body
	m_reach = rig.arms.empty() ? 0.6f * rig.height + 0.3f
			: rig.bones[size_t(rig.arms[0].upper)].length + rig.bones[size_t(rig.arms[0].lower)].length + 0.35f;
	m_knock = KNOCK * std::clamp(std::cbrt(rig.mass / 70), 0.4f, 1.8f);
	m_harm = (s32)std::clamp(std::lround(HARM * std::cbrt(rig.mass / 70)), 1L, 12L);
	// one with arms claws, one with horns gores, one that hunts bites, and the rest kick
	m_by = !rig.arms.empty() ? CLAWS : !rig.horns.empty() ? HORNS : m_temper == Temper::Hostile ? TEETH : HOOVES;
	m_heading = v["heading"].asFloat();
	m_wild = v["wild"].asBool();
	m_made = v["made"].asBool();
	m_fleece = v["fleece"].asUInt();
	if (v.isMember("hp"))
		m_saved_hp = (u16)v["hp"].asUInt();
	if (v.isMember("hp_max"))
		m_health = (u16)std::clamp(v["hp_max"].asUInt(), 1u, (unsigned)U16_MAX);
	m_random.seed(v["again"].asBool() ? m_seed : m_seed ^ (u32)std::random_device()());
	m_for = between(0, STAND_HI);
	m_call = between(0, CALL_HI);

	ObjectProperties &p = *self.accessObjectProperties();
	p.visual = OBJECTVISUAL_CREATURE;
	p.creature = specimen::line(body);
	p.physical = true;
	p.collideWithObjects = true;
	p.static_save = true;
	p.pointable = PointabilityType::POINTABLE;
	// a box round it standing, its feet at the bottom: about as wide as it's deep at the middle
	// (a giant's as wide as its body, sprint 195: a box is all the world has of it)
	const float half = std::clamp(rig.height * 0.3f, 0.08f, 4.0f);
	const float tall = std::max(rig.height * 1.15f, 0.15f);
	p.collisionbox = aabb3f(-half, 0, -half, half, tall, half);
	p.selectionbox = p.collisionbox;
	// a deer steps up a block, a crow half; a giant what its knee clears, a few blocks at most
	p.stepheight = std::clamp(rig.hip * 0.3f, rig.hip > 0.4f ? 1.05f : 0.55f, 4.0f) * BS;
	p.hp_max = m_health.value_or(healthOf(rig.mass));
	self.setArmorGroups(bare());
	self.setAcceleration(v3f(0, -kinds::gravity(*self.getEnv()), 0));
	self.setRotation(v3f(0, m_heading * core::RADTODEG, 0));
}

void Creature::step(EntitySAO &self, float dt, const CollisionMoveResult *moved)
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
	m_call -= dt * (m_doing == Doing::Chase ? 1 / CALL_CHASING : 1);
	if (m_call <= 0) {
		voice(self, "call");
		m_call = between(CALL_LO, CALL_HI);
	}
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

	const float wander = m_goal.kind == Goal::Kind::Go ? m_goal.pace * m_top : m_walk;
	const float speed = m_doing == Doing::Flee ? m_run : m_doing == Doing::Wander ? wander : m_doing == Doing::Chase ? m_closing : 0;
	if (speed > 0 || m_doing == Doing::Chase) {
		const float turn = TURN * (m_doing == Doing::Stand || m_doing == Doing::Wander ? 1 : 2) * dt;
		m_heading = wrapped(m_heading + std::clamp(wrapped(m_want - m_heading), -turn, turn));
	}
	const v3f ahead(std::sin(m_heading), 0, std::cos(m_heading));
	// it can't turn on the spot at a run: it slows into a sharp turn
	const float into = std::max(0.3f, std::cos(wrapped(m_want - m_heading)));
	const v3f want = ahead * (speed * (speed > 0 ? into : 0) * BS);
	// knocked back, it's carried by the blow till it finds its feet
	m_reeling = std::max(0.0f, m_reeling - dt);
	if (m_reeling > 0)
		return;
	v3f vel = self.getVelocity();
	const float ease = 1 - std::exp(-dt * ACCEL);
	vel.X += (want.X - vel.X) * ease;
	vel.Z += (want.Z - vel.Z) * ease;
	self.setVelocity(vel);
	self.setRotation(v3f(0, m_heading * core::RADTODEG, 0));
}

bool Creature::punch(EntitySAO &self, ServerActiveObject *puncher)
{
	if (shorn(self, puncher))
		return true;
	// the hurt itself is the engine's (by the tool, against its flesh); the knock, its weight's; what it does
	// about it, its temper's
	if (puncher)
	{
		// (as hard as what they hold is heavy, a blunt one leaving it reeling: sprint 208)
		const auto &melee = self.getEnv()->world().terra->melee;
		const melee::Melee::Shove shove = melee ? melee->shove(*puncher, m_mass) : melee::Melee::Shove{};
		knocked(self, self.getBasePosition() - puncher->getBasePosition(), shove.hard);
		if (shove.staggers > 0)
			staggered(shove.staggers);
	}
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

bool Creature::shorn(EntitySAO &self, ServerActiveObject *by)
{
	engine::World &world = self.getEnv()->world();
	const Creatures *all = world.terra->creatures.get();
	const Species *species = all ? all->species(m_species) : nullptr;
	if (!species || !species->fleece || !by || by->getType() != ACTIVEOBJECT_TYPE_PLAYER || !holds(*by, "shears"))
		return false;
	PlayerSAO &who = static_cast<PlayerSAO &>(*by);
	const u32 now = crops::Crops::now(*self.getEnv());
	if (now < m_fleece) {
		world.people.notify(who.getPlayer()->getName(), "It's shorn already: its wool grows back");
		return true;
	}
	m_fleece = now + (u32)(species->fleece->days * DAY);
	drops::fall(*self.getEnv(), self.getBasePosition() / BS + v3f(0, 0.3f, 0), { species->fleece->wool }, drops::Taken::Rough, m_random);
	wear::use(world, who);
	return true;
}

void Creature::staggered(float seconds)
{
	m_reeling = std::max(m_reeling, seconds);
	m_blow = -1;
	m_cool = std::max(m_cool, seconds);
}

// Knocked back along `away` (and up a little), as hard as a punch moves its weight, × `by`.
void Creature::knocked(EntitySAO &self, v3f away, float by)
{
	const float flat = std::hypot(away.X, away.Z);
	if (flat < 1e-3f)
		return;
	const float hard = std::clamp(PUNCHED * by / m_mass, PUNCHED_LO, PUNCHED_HI);
	v3f vel = self.getVelocity();
	vel.X += away.X / flat * hard * BS;
	vel.Z += away.Z / flat * hard * BS;
	vel.Y = std::max(vel.Y, 0.0f) + hard * PUNCHED_UP * BS;
	self.setVelocity(vel);
	m_reeling = std::max(m_reeling, REELS);
}

void Creature::voice(EntitySAO &self, const char *event)
{
	// its species without its mod's prefix ("fauna:zombie" → hurt/zombie): the store's sets are named for it, and a
	// name with a slash is the client's sound store's, not a mod's media (client/app/output/sound/audio.h, Audio::cue)
	const std::string name = m_species.substr(m_species.find(':') + 1);
	self.getEnv()->world().people.sound({ .media = std::string(event) + "/" + name,
			.at = self.getBasePosition() / BS + v3f(0, m_height * 0.85f, 0), .hear = std::max(16.0f, HEARD_PER_M * m_height) });
}

std::string Creature::state(const EntitySAO &self) const
{
	Json::Value v;
	v["species"] = m_species;
	v["seed"] = m_seed;
	v["heading"] = m_heading;
	v["hp"] = self.getHP();
	if (m_wild)
		v["wild"] = true;
	if (m_made)
		v["made"] = true;
	if (m_fleece)
		v["fleece"] = m_fleece;
	if (!m_genes.isNull())
		v["genes"] = m_genes;
	if (m_health)
		v["hp_max"] = *m_health;
	return kinds::write(v);
}

void Creature::hurt(EntitySAO &self, s32 was, const PlayerHPChangeReason &why)
{
	ServerActiveObject *by = why.object;
	const Creatures *all = self.getEnv()->world().terra->creatures.get();
	if (!all)
		return;
	const u16 who = by ? by->getId() : 0;
	if (self.getHP() < was)
		voice(self, self.getHP() == 0 ? "death" : "hurt");
	if (self.getHP() < was && all->heard.hurt)
		all->heard.hurt(self.getId(), self.getHP(), was - (s32)self.getHP(), who, why.part);
	if (self.getHP() != 0)
		return;
	const Species *species = all->species(m_species);
	if (species && !m_made && was > 0) {
		std::vector<Drop> left = species->drops;
		if (species->fleece && crops::Crops::now(*self.getEnv()) < m_fleece)
			std::erase_if(left, [&](const Drop &d) { return d.item == species->fleece->wool.item; });
		const drops::Taken taken = by && holds(*by, "knife") ? drops::Taken::Clean : drops::Taken::Rough;
		drops::fall(*self.getEnv(), self.getBasePosition() / BS + v3f(0, 0.3f, 0), left, taken, m_random);
	}
	if (all->heard.died)
		all->heard.died(self.getId(), who);
}

bool Creature::gone(EntitySAO &self, float dt)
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

u16 healthOf(float kg)
{
	// (to a giant's few hundred: a person 9, a mammoth 44, a storeys-tall giant ~200)
	return (u16)std::clamp(std::lround(2 * std::cbrt(std::max(kg, 0.0f))), 2L, 1000L);
}

float wrapped(float radians)
{
	return std::remainder(radians, 2 * 3.14159265f);
}

namespace {

bool holds(ServerActiveObject &who, const char *form)
{
	ItemStack selected;
	who.getWieldedItem(&selected);
	return itemgroup_get(selected.getDefinition(who.getEnv()->getGameDef()->idef()).groups, form) > 0;
}

} // namespace

} // namespace detail

using detail::Creature;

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
	const Creatures *all = self.getEnv()->world().terra->creatures.get();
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
