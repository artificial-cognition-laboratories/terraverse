// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/fighting.h"
#include "src/client/app/headless/hands/things.h"
#include "src/client/app/headless/skills/names.h"
#include "src/client/app/headless/skills/others.h"
#include "src/client/app/headless/skills/reach.h"
#include "src/client/world/objects/clientobject.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/build/define/items/tool.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/sim/machines/workshop/limits.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace headless::skills {

using namespace navigate;

namespace {

constexpr float GONE = 0.6f;    // s it's not there before it's sure of it
constexpr float LOST = 10;      // s unseen
constexpr float KEEPS = 0.62f;  // of its reach: how near it stands to what it fights
constexpr float CROWDED = 0.8f; // nodes: any nearer and it steps back
constexpr float SHOT_DEAD = 0.6f; // s from its last shot to one being gone, for that to be why
constexpr float TAKES_UP = 0.6f; // s for what it takes up to be in its hand
constexpr float SEEN = 0.5f;     // s: one unseen for longer isn't shot at
constexpr float NEARER = 0.7f;   // of a gun's range: how near it goes, once they're out of it
constexpr float RECENT = 6;     // s: a threat seen no longer ago than this still is one

// What a weapon does a second, all its harm together.
float harmOf(const ToolCapabilities &can)
{
	float harm = 0;
	for (const auto &[kind, much] : can.damageGroups)
		harm += much;
	return harm / std::max(can.full_punch_interval, 0.1f);
}

} // namespace

std::optional<u16> threatTo(const With &with, const v3f &at, float within)
{
	for (const Others::Other &o : with.others.near(at, within))
		if (o.threatens() && o.health > 0 && with.others.ago(o) < RECENT)
			return o.id;
	return std::nullopt;
}

std::optional<Refusal> Fighting::arm()
{
	if (const std::optional<int> gun = m_shooting.best()) {
		m_guards = false;
		m_gun = true;
		m_taking = TAKES_UP;
		if (const std::optional<std::string> why = *gun == o.with.things.held() ? std::nullopt : o.with.things.wield(*gun))
			return Refusal{ "cant_hold", *why };
		return std::nullopt;
	}
	const InventoryList *main = o.with.things.list(Things::List::MAIN);
	LocalPlayer &player = *o.with.client.getEnv().getLocalPlayer();
	ItemStack selected, hand;
	player.getWieldedItem(&selected, &hand);
	const IItemDefManager *idef = o.with.client.idef();
	float best = harmOf((selected.empty() ? hand : selected).getToolCapabilities(idef, &hand));
	int slot = -1;
	for (u32 i = 0; main && i < main->getSize(); i++) {
		const ItemStack &s = main->getItem(i);
		if (s.empty() || s.getDefinition(idef).type != ITEM_TOOL)
			continue;
		if (const float harm = harmOf(s.getToolCapabilities(idef, &hand)); harm > best * 1.05f) {
			best = harm;
			slot = (int)i;
		}
	}
	const std::string with = slot >= 0 ? main->getItem(slot).name : selected.name;
	m_guards = !with.empty() && itemgroup_get(idef->get(with).groups, "guards") > 0;
	if (slot >= 0)
		if (const std::optional<std::string> why = o.with.things.wield(slot))
			return Refusal{ "cant_hold", *why };
	return std::nullopt;
}

Json::Value Fighting::sofar() const
{
	Json::Value v;
	v["entity"] = o.whom;
	v["name"] = m_name;
	v["health"] = std::max(m_health, 0);
	v["struck"] = m_struck;
	return v;
}

Stepped Fighting::step(const Now &now)
{
	if (now.player.isDead())
		return failed({ "died", "it was killed", sofar() });
	if (now.player.hp < o.stops_below)
		return failed({ "hurt", "it's down to " + std::to_string(now.player.hp) + " of 20, and let it be", sofar() });
	if (!m_armed || now.resumed) {
		m_armed = true;
		if (std::optional<Refusal> no = arm())
			return failed(*no);
	}
	const Others::Other *other = o.with.others.find(o.whom);
	const bool there = o.with.others.there(o.whom);
	if (other) {
		if (m_health >= 0 && other->health < m_health)
			m_struck++;
		m_health = other->health;
		m_name = other->name;
		m_last = other->at;
	}
	const Stepped still{ .keys = Keys{ .yaw = now.yaw, .pitch = now.pitch }, .hands = Hands::Pressed{} };
	if (m_health == 0 || !there) {
		m_shooting.wait(now.dt);
		if ((m_gone += now.dt) < GONE && m_health != 0)
			return still;
		// it's dead if it was struck and is no more; one that walked out of the world as it knows it isn't
		// (nor one it only shot at, unless it went as it was shot at)
		const bool dead = m_health == 0 || (m_struck > 0 && (m_last - now.state.foot).getLength() < 8) || m_shooting.fired(GONE + SHOT_DEAD);
		if (!dead)
			return failed({ "target_lost", "it's gone", sofar() });
		if (m_health > 0)
			m_struck++; // (the blow that did it: it was gone before it said so)
		Json::Value v = sofar();
		v["outcome"] = "killed";
		v["health"] = 0;
		return finished(v);
	}
	m_gone = 0;
	if (!other || o.with.others.ago(*other) > LOST)
		return failed({ "target_lost", "it lost sight of it", sofar() });

	const v3f eye = now.player.getEyePosition() / BS, middle = other->at + v3f(0, other->tall * 0.6f, 0);
	if (m_shooting.ready())
		return shoot(now, *other, middle);
	if (m_gun && (m_taking -= now.dt) > 0) // it's on its way to its hand
		return { .keys = lookingAt(now, middle), .hands = Hands::Pressed{} };
	if (std::exchange(m_gun, false)) // its last round's gone: what else is there?
		if (std::optional<Refusal> no = arm())
			return failed(*no);
	const float reach = o.with.hands.reach();
	const float away = (middle - eye).getLength(), flat = std::hypot(middle.X - eye.X, middle.Z - eye.Z);
	if (away > reach * 1.3f + 1 || o.with.others.ago(*other) > 1.5)
		return nearer(now, middle, std::max(reach * KEEPS, 1.2f));
	m_going.reset();
	// face to face, at its weapon's length: held, the button lands a blow as often as the weapon can
	Keys keys = lookingAt(now, middle);
	keys.ahead = flat > reach * KEEPS;
	keys.back = flat < CROWDED;
	const PointedThing &at = o.with.hands.at();
	const bool on = at.type == POINTEDTHING_OBJECT && at.object_id == o.whom;
	return { .keys = keys, .hands = Hands::Pressed{ .dig = on, .place = m_guards && !on } };
}

Stepped Fighting::nearer(const Now &now, const v3f &middle, float within)
{
	if (!m_going)
		m_going = std::make_unique<Going>(Going::Opts{ .with = o.with, .able = workshop::limits(9.81f), .after = o.whom, .within = within });
	Stepped went = m_going->step(now);
	if (went.end) {
		m_going.reset();
		if (went.end->failed)
			return went;
		return { .keys = lookingAt(now, middle), .hands = Hands::Pressed{} };
	}
	went.hands = Hands::Pressed{};
	return went;
}

Stepped Fighting::shoot(const Now &now, const Others::Other &other, const v3f &middle)
{
	const float away = (middle - now.player.getEyePosition() / BS).getLength(), range = m_shooting.range();
	const bool seen = o.with.others.ago(other) < SEEN && m_shooting.clear(now, other);
	// (once it's on its way it goes well inside: at the very edge it would stop and start with each step they take)
	if (!seen || away > (m_going ? range * NEARER : range))
		return nearer(now, middle, seen ? range * NEARER * 0.9f : 1.5f);
	m_going.reset();
	return m_shooting.step(now, other);
}

std::optional<v3f> Fleeing::nearest(const v3f &foot) const
{
	const std::optional<u16> id = o.from ? o.from : threatTo(o.with, foot, o.clear);
	const Others::Other *other = id ? o.with.others.find(*id) : nullptr;
	if (!other || (other->at - foot).getLength() > o.clear)
		return std::nullopt;
	return other->at;
}

Stepped Fleeing::step(const Now &now)
{
	m_took += now.dt;
	const v3f foot = now.state.foot;
	const std::optional<v3f> from = nearest(foot);
	if (now.player.isDead())
		return failed({ "died", "it was killed" });
	Json::Value v;
	v["at"] = place::rounded(foot);
	v["took"] = place::round(m_took);
	if (!from && !m_going) {
		v["outcome"] = m_took < 0.1f ? "nothing_near" : "clear";
		return finished(v);
	}
	if (m_took > o.most)
		return failed({ "followed", "it ran, and it's still after it", v });
	if (!m_going) {
		if (++m_tries > 8)
			return failed({ "no_way", "there's nowhere to run to from here", v });
		m_going = std::make_unique<Going>(Going::Opts{ .with = o.with, .able = workshop::limits(9.81f),
			.goals = o.with.knowledge.ask([foot, from = *from, far = std::min(o.clear, 20.f)](const Knowledge::Ground &) {
				// straight away from it first, then more and more to either side
				std::vector<Goal> goals;
				const float away = std::atan2(foot.Z - from.Z, foot.X - from.X);
				for (const float turn : { 0.f, 0.6f, -0.6f, 1.2f, -1.2f, 1.8f, -1.8f })
					goals.push_back({ .at = foot + v3f(std::cos(away + turn), 0, std::sin(away + turn)) * far, .within = 4, .height = std::nullopt });
				return goals;
			}) });
	}
	Stepped went = m_going->step(now);
	if (!went.end)
		return went;
	m_going.reset();
	return { .keys = Keys{ .yaw = now.yaw, .pitch = now.pitch } };
}

namespace {

// Whatever threatens someone, or a place, fought as it comes; and near them the rest of the time.
class Guarding : public Skill
{
public:
	Guarding(const With &with, std::optional<u16> whom, v3f post, float within, std::optional<float> seconds) :
		m_with(with), m_whom(whom), m_post(post), m_within(within), m_seconds(seconds) {}

	Stepped step(const Now &now) override
	{
		m_took += now.dt;
		if (m_whom)
			if (const Others::Other *other = m_with.others.find(*m_whom))
				m_post = other->at;
		if (m_seconds && m_took >= *m_seconds && !m_fighting) {
			Json::Value v = sofar();
			v["outcome"] = "guarded";
			return finished(v);
		}
		if (!m_fighting)
			if (const std::optional<u16> threat = threatTo(m_with, m_post, m_within)) {
				m_going.reset();
				m_fighting = std::make_unique<Fighting>(Fighting::Opts{ .with = m_with, .whom = *threat });
			}
		if (m_fighting) {
			Stepped fought = m_fighting->step(now);
			if (!fought.end)
				return fought;
			m_fighting.reset();
			if (!fought.end->failed)
				m_killed++;
			else if (fought.end->failed->code == "died")
				return failed({ "died", "it was killed on guard", sofar() });
			return { .keys = Keys{ .yaw = now.yaw, .pitch = now.pitch }, .hands = Hands::Pressed{} };
		}
		if (!m_going && (m_post - now.state.foot).getLength() > 4) {
			std::promise<std::vector<Goal>> goals;
			goals.set_value({ Goal{ .at = m_post, .within = 3, .height = 3.f } });
			m_going = m_whom ? std::make_unique<Going>(Going::Opts{ .with = m_with, .able = workshop::limits(9.81f), .after = m_whom, .within = 3 })
							 : std::make_unique<Going>(Going::Opts{ .with = m_with, .able = workshop::limits(9.81f), .goals = goals.get_future() });
		}
		if (m_going) {
			Stepped went = m_going->step(now);
			if (!went.end)
				return went;
			m_going.reset();
			if (went.end->failed) {
				for (const std::string &key : sofar().getMemberNames())
					went.end->failed->more[key] = sofar()[key];
				return went;
			}
		}
		// round and round: what comes up behind it is seen in time
		return { .keys = Keys{ .yaw = now.yaw + now.dt * 1.2f, .pitch = 0.05f }, .hands = Hands::Pressed{} };
	}
	Json::Value progress() const override { return sofar(); }
	Json::Value sofar() const override
	{
		Json::Value v;
		v["killed"] = m_killed;
		v["took"] = place::round(m_took);
		return v;
	}

private:
	With m_with;
	std::optional<u16> m_whom;
	v3f m_post;
	float m_within;
	std::optional<float> m_seconds;
	std::unique_ptr<Going> m_going;
	std::unique_ptr<Fighting> m_fighting;
	float m_took = 0; // s
	int m_killed = 0;
};

u16 known(float id, const With &with)
{
	if (!with.others.find((u16)id))
		throw Refusal{ "unknown_entity", "it knows of no entity " + std::to_string((int)id) + ": entities says which it does" };
	return (u16)id;
}

} // namespace

std::unique_ptr<Skill> attack(Args &args, const With &with, const Now &now)
{
	const std::optional<float> entity = args.number("entity", 0, 65535);
	const std::optional<std::string> what = args.text("what");
	const float stops = args.number("stop_below", 0, 20).value_or(0);
	args.done();
	if (entity && what)
		throw Refusal{ "bad_args", "attack takes entity or what, or neither: the nearest threat" };
	std::optional<u16> whom;
	if (entity)
		whom = known(*entity, with);
	else if (what) {
		for (const Others::Other &o : with.others.near(now.state.foot, 48))
			if (!whom && o.kind == "creature" && o.health > 0 && with.others.ago(o) < 10 && names::matches(o.name, *what))
				whom = o.id;
	} else {
		whom = threatTo(with, now.state.foot, 32);
	}
	if (!whom)
		throw Refusal{ "nothing_there", what ? "it sees no " + *what + " near here" : "it sees nothing that threatens it" };
	if (with.others.find(*whom)->kind == "item")
		throw Refusal{ "not_alive", "that's a thing lying there: pickUp takes it" };
	return std::make_unique<Fighting>(Fighting::Opts{ .with = with, .whom = *whom, .stops_below = stops });
}

std::unique_ptr<Skill> flee(Args &args, const With &with, const Now &)
{
	const std::optional<float> entity = args.number("entity", 0, 65535);
	const float clear = args.number("clear", 6, 48).value_or(24);
	args.done();
	return std::make_unique<Fleeing>(Fleeing::Opts{ .with = with, .clear = clear, .from = entity ? std::optional<u16>(known(*entity, with)) : std::nullopt });
}

std::unique_ptr<Skill> guard(Args &args, const With &with, const Now &now)
{
	const std::optional<float> entity = args.number("entity", 0, 65535);
	const std::optional<Args::At> at = args.at("at", false);
	const float within = args.number("within", 3, 24).value_or(10);
	const std::optional<float> seconds = args.number("seconds", 1, 3600);
	args.done();
	if (entity && at)
		throw Refusal{ "bad_args", "guard takes entity or at, or neither: where it stands" };
	const std::optional<u16> whom = entity ? std::optional<u16>(known(*entity, with)) : std::nullopt;
	return std::make_unique<Guarding>(with, whom, at ? at->at : whom ? with.others.find(*whom)->at : now.state.foot, within, seconds);
}

} // namespace headless::skills
