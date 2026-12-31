// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/shooting.h"
#include "library/universe/arms/src/ballistics.h"
#include "library/universe/arms/src/bloom.h"
#include "src/client/app/headless/hands/things.h"
#include "src/client/app/headless/skills/reach.h"
#include "src/client/world/arms/table.h"
#include "src/client/world/objects/content_cao.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/client/world/session/ui_values.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/game/arms/motion.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/map/raycast.h"
#include <algorithm>
#include <cmath>
#include <json/json.h>
#include <numbers>

namespace headless::skills {

namespace {

constexpr float RAD = std::numbers::pi_v<float> / 180;
constexpr float HALF = 0.35f;              // nodes: half a body's width, and a little of its height, that a shot's to land in
constexpr float LEAST = 5, MOST = 40;      // nodes: the range of the worst gun there is, and of the best
constexpr float COOL = 0.15f;              // degrees: with no more than this of its shots left in it, there's nothing to wait for
constexpr float CHEST = 0.62f;             // of their height
constexpr float LOADS_EVERY = 1;           // s between askings
constexpr float AIR = 1.225f, FALL = 9.81f; // (as on Earth: the skills know no other yet)
constexpr float LATEST = 2;                // s of a shot's flight worked out

const Json::Value &gunsOf(const With &with) { return with.told.get("arms")["guns"]; }

int loadedIn(const ItemStack &stack)
{
	const std::string &v = stack.metadata.getString("loaded"); // (Guns' own)
	return v.empty() ? 0 : std::atoi(v.c_str());
}

// How long a shot takes to go so far, and how much it's fallen by then.
struct Flown { float took, fell; };
Flown flown(const arms::Shot &shot, float far)
{
	ballistics::Flight f{ v3f(0), v3f(shot.speed, 0, 0) };
	float t = 0;
	for (; f.pos.X < far && t < LATEST && f.vel.X > 1; t += ballistics::STEP)
		f = ballistics::step(f, shot, AIR, v3f(0, -FALL, 0), ballistics::STEP);
	return { t, -f.pos.Y };
}

} // namespace

std::optional<int> Shooting::best()
{
	const InventoryList *main = m_with.things.list(Things::List::MAIN);
	const Json::Value &guns = gunsOf(m_with);
	if (!main || !guns.isObject())
		return std::nullopt;
	if (ready()) // (put in its hand, by it or by who asked it to)
		return m_with.things.held();
	if (held())
		m_spent.insert(m_with.things.held());
	std::optional<int> slot;
	float most = 0;
	for (u32 i = 0; i < main->getSize(); i++) {
		const ItemStack &s = main->getItem(i);
		if (s.empty() || !guns.isMember(s.name) || m_spent.count((int)i))
			continue;
		const Json::Value &gun = guns[s.name];
		if (loadedIn(s) == 0 && m_with.things.count(gun["round"].asString()) == 0)
			continue;
		if (const float harm = gun["harm"].asFloat() * gun["rate"].asFloat(); harm > most) {
			most = harm;
			slot = (int)i;
		}
	}
	return slot;
}

std::optional<Shooting::Held> Shooting::held() const
{
	ItemStack selected, hand;
	m_with.client.getEnv().getLocalPlayer()->getWieldedItem(&selected, &hand);
	const Json::Value &guns = gunsOf(m_with);
	if (selected.empty() || !guns.isObject() || !guns.isMember(selected.name))
		return std::nullopt;
	const Json::Value &told = m_with.told.get("arms.held");
	Held h{ .gun = arms::gunOf(guns[selected.name]) };
	if (told.isObject() && told["gun"].asString() == selected.name) {
		h.loaded = told["loaded"].asInt();
		h.more = told["endless"].asBool() || told["carried"].asInt() > 0;
		h.reloading = told["reloading"].asBool();
	} else { // only just taken up: the server's yet to say
		h.loaded = loadedIn(selected);
		h.more = m_with.things.count(h.gun.round) > 0;
	}
	return h;
}

bool Shooting::ready() const
{
	const std::optional<Held> h = held();
	return h && (h->loaded > 0 || h->more || h->reloading);
}

float Shooting::range() const
{
	const std::optional<Held> h = held();
	if (!h)
		return 0;
	// (many pellets needn't all land)
	const float cone = arms::bloom::cone(h->gun, { .sighted = true }, 0), body = h->gun.pellets > 1 ? HALF * 2 : HALF;
	return std::clamp(cone > 0 ? body / std::tan(cone * RAD) : MOST, LEAST, MOST);
}

bool Shooting::clear(const Now &now, const Others::Other &whom) const
{
	ClientEnvironment &env = m_with.client.getEnv();
	const v3f eye = now.player.getEyePosition();
	RaycastState ray(core::line3d<f32>(eye, (whom.at + v3f(0, whom.tall * CHEST, 0)) * BS), /* objects */ true, false, std::nullopt);
	const u16 self = now.player.getCAO() ? now.player.getCAO()->getId() : 0;
	for (PointedThing p;;) {
		env.continueRaycast(&ray, &p);
		if (p.type == POINTEDTHING_NOTHING)
			return true;
		if (p.type == POINTEDTHING_OBJECT) {
			if (p.object_id == whom.id)
				return true;
			// (a shot goes over what's lying there)
			const Others::Other *other = m_with.others.find(p.object_id);
			if (p.object_id != self && !(other && other->kind == "item"))
				return false;
		} else if (m_with.client.ndef()->get(env.getMap().getNode(p.node_undersurface)).walkable) {
			return false; // (and through grass, as Shots does)
		}
	}
}

v3f Shooting::aim(const Now &now, const Others::Other &whom, const arms::Gun &gun) const
{
	const v3f at = whom.at + v3f(0, whom.tall * CHEST, 0) + whom.going * (float)m_with.others.ago(whom);
	const Flown f = flown(gun.shot, (at - now.player.getEyePosition() / BS).getLength());
	return at + whom.going * f.took + v3f(0, f.fell, 0);
}

Stepped Shooting::step(const Now &now, const Others::Other &whom)
{
	const std::optional<Held> h = held();
	m_since += now.dt;
	m_asked += now.dt;
	m_heat = arms::bloom::cooled(m_heat, now.dt);
	if (!h)
		return idle(now);
	const v3f at = aim(now, whom, h->gun);
	Stepped out{ .keys = lookingAt(now, at), .hands = Hands::Pressed{ .place = true } }; // (down its sights)
	if (h->loaded == 0 && h->gun.action != arms::Action::DRAW) {
		m_pulled = false;
		if (!h->reloading && m_asked > LOADS_EVERY) {
			m_asked = 0;
			out.hands->reload = true;
		}
		return out;
	}
	// on them: what's left to turn is less than they're wide from here; and so is where the shots thrown off by the last go
	const float far = std::max((at - now.player.getEyePosition() / BS).getLength(), 0.5f), wide = std::atan(HALF / far);
	const float turn = std::remainder(out.keys->yaw - now.yaw, 2 * std::numbers::pi_v<float>) * std::cos(now.pitch);
	const float cone = arms::bloom::cone(h->gun, arms::motionOf(now.player), m_heat) * RAD;
	const bool on = std::hypot(turn, out.keys->pitch - now.pitch) < wide * 0.6f && (m_heat < COOL || cone < wide) && clear(now, whom);
	out.hands->dig = pull(*h, now.dt, on);
	return out;
}

bool Shooting::pull(const Held &h, float dt, bool on)
{
	const float apart = 1 / std::max(h.gun.rate, 0.1f);
	switch (h.gun.action) {
	case arms::Action::DRAW: // drawn all the while, and loosed once it's whole and on them
		m_drawn = m_pulled ? m_drawn + dt : 0;
		m_pulled = !(m_pulled && on && m_drawn > h.gun.draw) && m_since > apart;
		if (!m_pulled && m_drawn > h.gun.draw)
			m_since = m_drawn = 0;
		return m_pulled;
	case arms::Action::AUTO: // (barrels that spin are kept spinning)
		m_pulled = on || (h.gun.spin > 0 && m_pulled);
		if (m_pulled && m_since >= apart) {
			m_since = 0;
			m_heat = arms::bloom::fired(h.gun, m_heat);
		}
		return m_pulled;
	default: // a pull a shot: let go between
		m_pulled = !m_pulled && on && m_since >= apart;
		if (m_pulled) {
			m_since = 0;
			m_heat = arms::bloom::fired(h.gun, m_heat);
		}
		return m_pulled;
	}
}

} // namespace headless::skills
