// Terraverse: a creature after something (creature.h): what it does about players it sees, striking one in reach,
// and what a mod's goal has it do, breaking what's in its way (sprint 185).
#include "src/engine/runtime/game/creatures/creature.h"

#include "src/engine/engine.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/state/objects/collision.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include <algorithm>
#include <cmath>

namespace creatures::detail {

// What it does about players: looks about for one now and then; goes after one seen, and strikes it in reach.
void Creature::hunt(EntitySAO &self, float dt)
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
			if (m_doing != Doing::Chase)
				voice(self, "call"); // it's seen them, and says so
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
	m_closing = reached ? 0 : m_goal.kind == Goal::Kind::Chase ? m_goal.pace * m_top : m_chase;
	if (reached && m_blow < 0 && m_cool <= 0 && std::fabs(wrapped(m_want - m_heading)) < AIM) {
		m_blow = 0;
		m_cool = temper.every;
		voice(self, "attack");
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
void Creature::driven(EntitySAO &self, float dt, const CollisionMoveResult *moved)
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
		engine::World &world = env.world();
		const std::string block = world.nodes->get(env.getMap().getNode(c.node_p)).name;
		if (interact::dig(world, nullptr, c.node_p))
			if (const Creatures *all = world.terra->creatures.get(); all && all->heard.broke)
				all->heard.broke(self.getId(), c.node_p, block);
		break;
	}
}

// The nearest player in sight within `metres`, its eyes to theirs.
PlayerSAO *Creature::seen(EntitySAO &self, float metres)
{
	ServerEnvironment *env = self.getEnv();
	const v3f eyes = self.getBasePosition() + v3f(0, m_height * 0.9f * BS, 0);
	PlayerSAO *best = nullptr;
	float nearest = metres * BS;
	for (RemotePlayer *player : env->getPlayers()) {
		PlayerSAO *p = player->getPlayerSAO();
		if (!p || p->isGone() || player->unseen)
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
void Creature::strike(EntitySAO &self, ServerActiveObject &target, v3f to)
{
	if (target.getType() != ACTIVEOBJECT_TYPE_PLAYER)
		return;
	PlayerSAO &p = static_cast<PlayerSAO &>(target);
	PlayerHPChangeReason why(PlayerHPChangeReason::PLAYER_PUNCH, &self);
	why.by = m_by;
	why.by_hand = true;
	p.setHP((s32)p.getHP() - m_harm, why);
	const float flat = std::max(std::hypot(to.X, to.Z), 1e-3f);
	const v3f knock = v3f(to.X / flat * m_knock, KNOCK_UP, to.Z / flat * m_knock) * BS;
	self.getEnv()->world().people.push(p.getPeerID(), knock);
}

} // namespace creatures::detail
