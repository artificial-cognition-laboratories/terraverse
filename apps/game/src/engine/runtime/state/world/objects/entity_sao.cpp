// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2013 celeron55, Perttu Ahola <celeron55@gmail.com>
// Copyright (C) 2013-2020 Luanti core developers & community

#include "src/engine/engine.h"
#include "src/engine/runtime/game/damage/dealt.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "library/universe/worlds/gen/terra/planet/src/atlas.h" // Terraverse
#include "AnimSpec.h"
#include "src/engine/runtime/state/objects/collision.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/platform/base/printing.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/util/data/serialize.h"

EntitySAO::EntitySAO(ServerEnvironment *env, v3f pos, const std::string &data)
	: UnitSAO(env, pos)
{
	std::string name;
	std::string state;
	u16 hp = 1;
	v3f velocity;
	v3f rotation;

	while (!data.empty()) { // breakable, run for one iteration
		std::istringstream is(data, std::ios::binary);
		// Servers < 5.0.0-dev (PROTOCOL_VERSION < 37) had improper compatibility code,
		// only handling exactly 'version=0' and 'version=1'. See commit 67049eba. Thus,
		// we need another variable to build on top of 'version=1'. Ugly hack but works™
		u8 version2 = 0;
		u8 version = readU8(is);

		name = deSerializeString16(is);
		state = deSerializeString32(is);

		if (version < 1)
			break;

		hp = readU16(is);
		velocity = readV3F1000(is);
		// yaw must be yaw to be backwards-compatible
		rotation.Y = readF1000(is);

		if (canRead(is))
			version2 = readU8(is);

		if (version2 < 1) // PROTOCOL_VERSION < 37
			break;

		// version2 >= 1
		rotation.X = readF1000(is);
		rotation.Z = readF1000(is);

		if (version2 < 2) {
			m_guid = env->getGUIDGenerator().next();
			break;
		}

		m_guid.deSerialize(is);

		// if (version2 < 3)
		//     break;
		// <read new values>
		break;
	}

	// create object
	infostream << "EntitySAO(name=\"" << name << "\" state is ";
	if (state.empty())
		infostream << "empty";
	else
		infostream << state.size() << " bytes";
	infostream << ")" << std::endl;

	m_init_name = name;
	m_init_state = state;
	m_hp = hp;
	m_velocity = velocity;
	m_rotation = rotation;
}

EntitySAO::EntitySAO(ServerEnvironment *env, v3f pos, const std::string &name,
		const std::string &state) :
		UnitSAO(env, pos),
		m_init_name(name), m_init_state(state),
		m_guid(env->getGUIDGenerator().next())
{
}

EntitySAO::EntitySAO(ServerEnvironment *env, v3f pos, const std::string &name, std::unique_ptr<EntityKind> kind) :
		UnitSAO(env, pos),
		m_init_name(name),
		m_kind(std::move(kind)),
		m_guid(env->getGUIDGenerator().next())
{
}

EntitySAO::~EntitySAO()
{
	assert(m_env);

	for (u32 attached_particle_spawner : m_attached_particle_spawners) {
		m_env->deleteParticleSpawner(attached_particle_spawner, false);
	}
}

void EntitySAO::addedToEnvironment(u32 dtime_s)
{
	ServerActiveObject::addedToEnvironment(dtime_s);

	// Terraverse (sprint 119): its kind is native (server/kinds.h)
	if (!m_kind) // (unless it was given one whole)
		m_kind = entityKind(m_init_name);
	if (m_kind) {
		m_kind->activate(*this, m_init_state, dtime_s);
		m_hp = m_prop.hp_max;
	} else {
		// It's an unknown object
		// Use entitystring as infotext for debugging
		m_prop.infotext = m_init_name;
		// Set unknown object texture
		m_prop.textures.clear();
		m_prop.textures.emplace_back("unknown_object.png");
	}
}

void EntitySAO::step(float dtime, bool send_recommended)
{
	if (!m_properties_sent) {
		m_properties_sent = true;
		std::string str = getPropertyPacket();
		// create message and add to list
		m_messages_out.emplace(getId(), true, std::move(str));
	}

	if (!m_texture_modifier_sent) {
		m_texture_modifier_sent = true;
		m_messages_out.emplace(getId(), true, generateSetTextureModCommand());
	}

	// If attached, check that our parent is still there. If it isn't, detach.
	if (m_attachment_parent_id && !getParent()) {
		// This is handled when objects are removed from the map
		warningstream << "EntitySAO::step() " << m_init_name << " at " << m_last_sent_position << ", id=" << m_id <<
			" is attached to nonexistent parent. This is a bug." << std::endl;
		clearParentAttachment();
		sendPosition(false, true);
	}

	m_last_sent_position_timer += dtime;

	CollisionMoveResult moveresult, *moveresult_p = nullptr;

	// Each frame, parent position is copied if the object is attached, otherwise it's calculated normally
	// If the object gets detached this comes into effect automatically from the last known origin
	if (auto *parent = getParent()) {
		setBasePosition(parent->getBasePosition());
		m_velocity = v3f(0,0,0);
		m_acceleration = v3f(0,0,0);
	} else {
		const v3f was = getBasePosition(); // Terraverse: for carry()
		if (m_driven) {
			// Terraverse: the workshop's physics moved it (sprint 57)
		} else if(m_prop.physical){
			aabb3f box = m_prop.collisionbox;
			box.MinEdge *= BS;
			box.MaxEdge *= BS;
			v3f p_pos = getBasePosition();
			v3f p_velocity = m_velocity;
			v3f p_acceleration = m_acceleration;
			moveresult = collisionMoveSimple(m_env, m_env->getGameDef(),
					box, m_prop.stepheight, dtime,
					&p_pos, &p_velocity, p_acceleration,
					this, m_prop.collideWithObjects, m_prop.step_up_mode);
			moveresult_p = &moveresult;

			// Apply results
			setBasePosition(p_pos);
			m_velocity = p_velocity;
			m_acceleration = p_acceleration;
		} else {
			addPos((m_velocity + m_acceleration * 0.5f * dtime) * dtime);
			m_velocity += dtime * m_acceleration;
		}
		carry(was);

		if (m_prop.automatic_face_movement_dir &&
				(fabs(m_velocity.Z) > 0.001 || fabs(m_velocity.X) > 0.001)) {
			float target_yaw = atan2(m_velocity.Z, m_velocity.X) * 180 / M_PI
				+ m_prop.automatic_face_movement_dir_offset;
			float max_rotation_per_sec =
					m_prop.automatic_face_movement_max_rotation_per_sec;

			if (max_rotation_per_sec > 0) {
				m_rotation.Y = wrapDegrees_0_360(m_rotation.Y);
				wrappedApproachShortest(m_rotation.Y, target_yaw,
					dtime * max_rotation_per_sec, 360.f);
			} else {
				// Negative values of max_rotation_per_sec mean disabled.
				m_rotation.Y = target_yaw;
			}
		}
	}

	if (std::abs(m_prop.automatic_rotate) > 0.001f) {
		m_rotation_add_yaw = modulo360f(m_rotation_add_yaw + dtime * core::RADTODEG *
				m_prop.automatic_rotate);
	}

	if (m_kind && !isGone())
		m_kind->step(*this, dtime, moveresult_p);

	if (!send_recommended)
		return;

	if(!isAttached())
	{
		// TODO: force send when acceleration changes enough?
		float minchange = 0.2*BS;
		if(m_last_sent_position_timer > 1.0){
			minchange = 0.01*BS;
		} else if(m_last_sent_position_timer > 0.2){
			minchange = 0.05*BS;
		}
		// Terraverse: moved by physics, every pose it moves to is sent, for a client to draw it
		// smoothly between them (sprint 156: pose_buffer.h)
		const float turns = m_driven ? 0.05f : 1.0f;
		if (m_driven)
			minchange = 0.002f * BS;
		float move_d = getBasePosition().getDistanceFrom(m_last_sent_position);
		move_d += m_last_sent_move_precision;
		float vel_d = m_velocity.getDistanceFrom(m_last_sent_velocity);
		if (move_d > minchange || vel_d > minchange ||
				std::fabs(m_rotation.X - m_last_sent_rotation.X) > turns ||
				std::fabs(m_rotation.Y - m_last_sent_rotation.Y) > turns ||
				std::fabs(m_rotation.Z - m_last_sent_rotation.Z) > turns) {

			sendPosition(true, false);
		}
	}

	sendOutdatedData();
}

std::string EntitySAO::getClientInitializationData(u16 protocol_version)
{
	std::ostringstream os(std::ios::binary);

	// PROTOCOL_VERSION >= 37
	writeU8(os, 1); // version
	os << serializeString16(m_init_name); // name
	writeU8(os, 0); // is_player
	writeU16(os, getId()); //id
	writeV3F32(os, getBasePosition());
	writeV3F32(os, m_rotation);
	writeU16(os, m_hp);

	std::ostringstream msg_os(std::ios::binary);
	int message_count = 0;
	auto append_message = [&](const std::string &message) {
		msg_os << serializeString32(message);
		++message_count;
	};

	append_message(getPropertyPacket());
	append_message(generateUpdateArmorGroupsCommand());
	for (const auto &[track, anim] : getAnimation().tracks) {
		if (anim.state != TrackAnimation::State::STOPPED)
			append_message(generateUpdateAnimationCommand(track));
	}
	for (const auto &bone_override : m_bone_override) {
		append_message(generateUpdateBoneOverrideCommand(
			bone_override.first, bone_override.second));
	}
	append_message(generateUpdateAttachmentCommand());

	for (const auto &id : getAttachmentChildIds()) {
		if (ServerActiveObject *obj = m_env->getActiveObject(id)) {
			append_message(obj->generateUpdateInfantCommand(
				id, protocol_version));
		}
	}

	append_message(generateSetTextureModCommand());

	writeU8(os, message_count);
	std::string serialized = msg_os.str();
	os.write(serialized.c_str(), serialized.size());

	return os.str();
}

void EntitySAO::getStaticData(std::string *result) const
{
	assert(isStaticAllowed());

	std::ostringstream os(std::ios::binary);
	// version must be 1 to keep backwards-compatibility. See version2
	writeU8(os, 1);
	// name
	os<<serializeString16(m_init_name);
	// state
	if (m_kind) {
		os << serializeString32(m_kind->state(*this));
	} else {
		os<<serializeString32(m_init_state);
	}
	writeU16(os, m_hp);
	writeV3F1000(os, clampToF1000(m_velocity));
	// yaw
	writeF1000(os, m_rotation.Y);

	// version2. Increase this variable for new values
	writeU8(os, 2);

	writeF1000(os, m_rotation.X);
	writeF1000(os, m_rotation.Z);

	m_guid.serialize(os);

	// <write new values>

	*result = os.str();
}

u32 EntitySAO::punch(v3f dir,
		const ToolCapabilities &toolcap,
		ServerActiveObject *puncher,
		float time_from_last_punch,
		u16 initial_wear,
		const Landed &landed)
{
	if (!m_kind) {
		// an entity of no kind goes when it's punched
		markForRemoval();
		return 0;
	}

	s32 old_hp = getHP();
	ItemStack selected_item, hand_item;
	ItemStack tool_item;
	if (puncher)
		tool_item = puncher->getWieldedItem(&selected_item, &hand_item);

	PunchDamageResult result = getPunchDamage(
			m_armor_groups,
			toolcap,
			puncher ? &tool_item : nullptr,
			time_from_last_punch,
			initial_wear);

	const bool damage_handled = m_kind->punch(*this, puncher);

	if (!damage_handled) {
		if (result.did_punch) {
			PlayerHPChangeReason why(PlayerHPChangeReason::PLAYER_PUNCH, puncher);
			why.struck(landed);
			setHP((s32)getHP() - (s32)std::lround(result.damage * landed.harm), why);
		}
	}

	if (puncher) {
		actionstream << puncher->getDescription() << " (id=" << puncher->getId() <<
				", hp=" << puncher->getHP() << ")";
	} else {
		actionstream << "(none)";
	}
	actionstream << " punched " <<
		  getDescription() << " (id=" << m_id << ", hp=" << m_hp <<
		  "), damage=" << (old_hp - (s32)getHP()) <<
		  (damage_handled ? " (handled by its kind)" : "") << std::endl;
	// TODO: give Lua control over wear
	return result.wear;
}

void EntitySAO::rightClick(ServerActiveObject *clicker)
{
	// Terraverse: used, as its kind says (F on a dropped item takes it)
	if (auto *player = dynamic_cast<PlayerSAO *>(clicker); player && m_kind && !isGone())
		m_kind->use(*this, *player);
}

void EntitySAO::setPos(const v3f &pos)
{
	if(isAttached())
		return;
	setBasePosition(pos);
	sendPosition(false, true);
}

void EntitySAO::moveTo(v3f pos, bool continuous)
{
	if(isAttached())
		return;
	setBasePosition(pos);
	if(!continuous)
		sendPosition(true, true);
}

float EntitySAO::getMinimumSavedMovement()
{
	return 0.1 * BS;
}

std::string EntitySAO::getDescription()
{
	std::ostringstream oss;
	oss << "EntitySAO \"" << m_init_name << "\" ";
	auto pos = floatToInt(getBasePosition(), BS);
	oss << "at " << pos;
	return oss.str();
}

void EntitySAO::setHP(s32 hp, const PlayerHPChangeReason &reason)
{
	const s32 was = m_hp;
	// Terraverse (sprint 196): scaled by who struck it and their stats
	if (m_env && hp < was) {
		const stats::Table::Blow blow = m_env->world().stats.blow(*this, was - hp, reason);
		hp = was - stats::Table::taken(blow.body + blow.element);
	}
	m_hp = rangelim(hp, 0, U16_MAX);
	// Terraverse: its kind hears of it (a creature tells the mods, sprint 185)
	if (m_kind && (s32)m_hp != was && !isGone())
		m_kind->hurt(*this, was, reason);
	if (!isGone())
		damage::tell(*this, was, m_hp, reason); // Terraverse: its striker told (sprint 191)

	sendPunchCommand();

	if (m_hp == 0 && !isGone())
		markForRemoval();
}

u16 EntitySAO::getHP() const
{
	return m_hp;
}

std::string EntitySAO::getGUID() const
{
	// The "@" ensures that entity GUIDs are easily recognizable
	// and makes it obvious that they can't collide with player names.
	return "@" + m_guid.base64();
}

void EntitySAO::setVelocity(v3f velocity)
{
	m_velocity = velocity;
}

v3f EntitySAO::getVelocity()
{
	return m_velocity;
}

void EntitySAO::setAcceleration(v3f acceleration)
{
	m_acceleration = acceleration;
}

v3f EntitySAO::getAcceleration()
{
	return m_acceleration;
}

void EntitySAO::setTextureMod(const std::string &mod)
{
	if (m_texture_modifier == mod)
		return;
	m_texture_modifier = mod;
	m_texture_modifier_sent = false;
}

std::string EntitySAO::getTextureMod() const
{
	return m_texture_modifier;
}

std::string EntitySAO::generateSetTextureModCommand() const
{
	std::ostringstream os(std::ios::binary);
	// command
	writeU8(os, AO_CMD_SET_TEXTURE_MOD);
	// parameters
	os << serializeString16(m_texture_modifier);
	return os.str();
}

std::string EntitySAO::generateSetSpriteCommand(v2s16 p, u16 num_frames,
	f32 framelength, bool select_horiz_by_yawpitch)
{
	std::ostringstream os(std::ios::binary);
	// command
	writeU8(os, AO_CMD_SET_SPRITE);
	// parameters
	writeV2S16(os, p);
	writeU16(os, num_frames);
	writeF32(os, framelength);
	writeU8(os, select_horiz_by_yawpitch);
	return os.str();
}

void EntitySAO::setSprite(v2s16 p, int num_frames, float framelength,
		bool select_horiz_by_yawpitch)
{
	std::string str = generateSetSpriteCommand(
		p,
		num_frames,
		framelength,
		select_horiz_by_yawpitch
	);
	// create message and add to list
	m_messages_out.emplace(getId(), true, str);
}

std::string EntitySAO::getName()
{
	return m_init_name;
}

std::string EntitySAO::getPropertyPacket()
{
	return generateSetPropertiesCommand(m_prop);
}

void EntitySAO::sendPosition(bool do_interpolate, bool is_movement_end)
{
	// If the object is attached client-side, don't waste bandwidth sending its position to clients
	if(isAttached())
		return;

	// Send attachment updates instantly to the client prior updating position
	sendOutdatedData();

	m_last_sent_move_precision = getBasePosition().getDistanceFrom(
			m_last_sent_position);
	m_last_sent_position_timer = 0;
	m_last_sent_position = getBasePosition();
	m_last_sent_velocity = m_velocity;
	//m_last_sent_acceleration = m_acceleration;
	m_last_sent_rotation = m_rotation;

	float update_interval = m_env->getSendRecommendedInterval();

	std::string str = generateUpdatePositionCommand(
		getBasePosition(),
		m_velocity,
		m_acceleration,
		m_rotation,
		do_interpolate,
		is_movement_end,
		update_interval,
		m_rotation_interpolate
	);
	// Reset per-update rotation interpolation flag to default
	m_rotation_interpolate = true;
	// create message and add to list
	m_messages_out.emplace(getId(), false, str);
}

bool EntitySAO::getCollisionBox(aabb3f *toset) const
{
	if (m_prop.physical)
	{
		//update collision box
		toset->MinEdge = m_prop.collisionbox.MinEdge * BS;
		toset->MaxEdge = m_prop.collisionbox.MaxEdge * BS;

		toset->MinEdge += getBasePosition();
		toset->MaxEdge += getBasePosition();

		return true;
	}

	return false;
}

bool EntitySAO::getSelectionBox(aabb3f *toset) const
{
	if (!m_prop.is_visible) {
		return false;
	}

	toset->MinEdge = m_prop.selectionbox.MinEdge * BS;
	toset->MaxEdge = m_prop.selectionbox.MaxEdge * BS;

	return true;
}

bool EntitySAO::collideWithObjects() const
{
	return m_prop.collideWithObjects;
}

void EntitySAO::sendParts(const std::string &data, bool reliable)
{
	std::ostringstream os(std::ios::binary);
	writeU8(os, AO_CMD_SET_PARTS);
	os << data;
	m_messages_out.emplace(getId(), reliable, os.str());
}

void EntitySAO::carry(const v3f &was)
{
	// across a seam of an atlas: where it is in the grid it's in now, its
	// motion turned with the grid (Atlas::carry)
	const planet::Atlas *atlas = m_env->world().atlas ? &*m_env->world().atlas : nullptr;
	if (!atlas)
		return;
	const v3f now = getBasePosition() / BS;
	const std::optional<planet::Atlas::Carried> c =
			atlas->carry(was.X / BS, was.Y / BS, was.Z / BS, now.X, now.Y, now.Z);
	if (!c)
		return;
	setBasePosition(v3f(c->x, c->y, c->z) * BS);
	const f32 cs = std::cos(c->angle), sn = std::sin(c->angle);
	const auto turn = [&](v3f &v) { v = v3f(v.X * cs - v.Z * sn, v.Y, v.X * sn + v.Z * cs); };
	turn(m_velocity);
	turn(m_acceleration);
	m_rotation.Y = wrapDegrees_0_360(m_rotation.Y + (f32)(c->angle * 180 / M_PI));
}
