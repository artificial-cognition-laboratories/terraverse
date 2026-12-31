// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/guns.h"

#include "src/engine/runtime/game/people.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/arms/bullets.h"
#include "src/engine/runtime/game/arms/effects.h"
#include "src/engine/runtime/game/arms/motion.h"
#include "src/engine/runtime/game/arms/shots.h"
#include "src/engine/runtime/game/arms/table.h"
#include "src/engine/runtime/game/arms/told.h"
#include "library/universe/arms/src/ballistics.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/build/define/items/inventory.h"
#include <cmath>
#include <json/json.h>
#include <random>

namespace arms {

namespace {
const char *const LOADED = "loaded"; // the rounds in a gun: its item's metadata
constexpr float SLACK = 0.8f;        // of a gun's interval: shots bunch on the network
constexpr float MUZZLE = 0.6f;       // m ahead of the eyes a shot leaves from
constexpr float LEAST_DRAWN = 0.25f; // a bow let go sooner is let down, its arrow kept
constexpr const char *ACTIONS[] = { "single", "bolt", "lever", "pump", "revolver", "semi", "burst", "auto", "draw" };
static_assert(std::size(ACTIONS) == (size_t)Action::Count);
std::string json(const Json::Value &v);
u16 loadedIn(const ItemStack &stack);
bool endless(engine::World &world, PlayerSAO &who); // in creative, rounds aren't spent
void spend(engine::World &world, PlayerSAO &who, const std::string &round); // one of them, from what they carry
} // namespace

void Guns::fire(PlayerSAO &who, v3f dir, std::optional<v3f> from)
{
	const std::string name = who.getPlayer()->getName();
	auto gun = held(who);
	if (!gun || !(dir.getLengthSQ() > 0.5f && dir.getLengthSQ() < 2))
		return;
	auto &[spec, stack] = *gun;
	const u16 loaded = ready(who, *spec, stack);
	if (!loaded)
		return;
	if (m_reloading.count(name)) {
		// a round at a time: what's in it can be fired, and the loading's broken off
		if (spec->loads != Loads::EACH)
			return;
		m_reloading.erase(name);
	}
	const Clock::time_point now = Clock::now();
	const auto last = m_fired.find(name);
	if (last != m_fired.end() && std::chrono::duration<float>(now - last->second).count() < SLACK / spec->rate)
		return;
	// the gun's bloom: its cone as they're moving, and the shots just fired (the crosshair shows the same)
	Heat &heat = m_heat[name];
	heat.degrees = bloom::cooled(heat.degrees, std::chrono::duration<float>(now - heat.at).count());
	heat.at = now;
	const float cone = bloom::cone(*spec, motionOf(*who.getPlayer()), heat.degrees);
	heat.degrees = bloom::fired(*spec, heat.degrees);
	Shot shot = spec->shot;
	if (spec->action == Action::DRAW) {
		const float drawn = loosed(name, *spec);
		if (drawn < LEAST_DRAWN) { // let down, not loosed
			who.tell(told::message({ .doing = told::Doing::STOPPED, .loaded = true }));
			return;
		}
		shot.speed *= drawn;
		spend(o.world, who, spec->round);
	} else {
		stack.metadata.setString(LOADED, std::to_string(loaded - 1));
		who.setWieldedItem(stack);
	}
	m_fired[name] = now;
	who.tell(told::message({ .doing = told::Doing::FIRED, .loaded = loaded > 1 }));
	dir.normalize();
	const v3f muzzle = from.value_or(who.getEyePosition() / BS + dir * MUZZLE);
	// a gun with effects of its own: its flash at the muzzle of the gun in their hands (the clients put an effect
	// held by a figure at the far end of what it holds), each shot's tracer flown to where it landed (Bullets)
	const bool own = spec->muzzle_effect || spec->tracer_effect || spec->impact_effect || spec->bursts || spec->sticks;
	const Shots::Stops stops = spec->bursts || spec->sticks ? Shots::Stops::AT_FIRST : Shots::Stops::WHEN_SPENT;
	Gun as_fired = *spec;
	as_fired.shot = shot;
	if (spec->muzzle_effect)
		o.bullets.flash(*spec->muzzle_effect, who.getId());
	else if (spec->action != Action::DRAW)
		o.effects.muzzle(muzzle, dir);
	if (spec->sound)
		o.effects.report(*spec->sound, muzzle);
	for (u16 k = 0; k < spec->pellets; k++) {
		// (seen flying, it lands when it's seen to arrive: Bullets)
		const Shots::Hit hit = o.shots.fire(muzzle, ballistics::strayed(dir, cone, m_random), shot, &who,
				own ? Shots::Seen::Unseen : Shots::Seen::Traced, own ? Shots::Landing::LATER : Shots::Landing::NOW, stops);
		if (own)
			o.bullets.fly(muzzle, hit, as_fired, who.getId());
	}
}

void Guns::reload(PlayerSAO &who)
{
	const std::string name = who.getPlayer()->getName();
	auto gun = held(who);
	if (!gun || m_reloading.count(name))
		return;
	auto &[spec, stack] = *gun;
	if (spec->action == Action::DRAW || loadedIn(stack) >= spec->magazine || !(carried(who, spec->round) || endless(o.world, who)))
		return;
	who.tell(told::message({ .doing = told::Doing::LOADING, .seconds = spec->reload, .loaded = loadedIn(stack) > 0 }));
	if (spec->reload_sound)
		o.effects.report(*spec->reload_sound, who.getBasePosition() / BS + v3f(0, 1.2f, 0));
	m_reloading[name] = { Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<float>(spec->reload)), who.getWieldIndex() };
}

void Guns::draw(PlayerSAO &who)
{
	const auto gun = held(who);
	if (!gun || gun->first->action != Action::DRAW || !ready(who, *gun->first, gun->second))
		return;
	m_drawing[who.getPlayer()->getName()] = Clock::now();
	who.tell(told::message({ .doing = told::Doing::DRAWING, .seconds = gun->first->draw, .loaded = true }));
}

float Guns::loosed(const std::string &name, const Gun &gun)
{
	const auto since = m_drawing.find(name);
	if (since == m_drawing.end())
		return 0;
	const float s = std::chrono::duration<float>(Clock::now() - since->second).count();
	m_drawing.erase(since);
	return std::min(s / std::max(gun.draw, 0.01f), 1.f);
}

u16 Guns::ready(PlayerSAO &who, const Gun &gun, const ItemStack &stack) const
{
	if (gun.action != Action::DRAW)
		return loadedIn(stack);
	return endless(o.world, who) ? 999 : (u16)std::min<u32>(carried(who, gun.round), 999);
}

void Guns::tell(RemotePlayer *player) const
{
	Json::Value v;
	v["guns"] = Json::Value(Json::objectValue);
	for (const auto &[item, gun] : o.table.guns) {
		Json::Value &g = v["guns"][item];
		g["rate"] = gun.rate;
		g["action"] = ACTIONS[(size_t)gun.action];
		g["burst"] = gun.burst;
		g["spin"] = gun.spin;
		g["draw"] = gun.draw;
		g["zoom"] = gun.zoom;
		g["magazine"] = gun.magazine;
		g["each"] = gun.loads == Loads::EACH;
		g["reload"] = gun.reload;
		g["round"] = gun.round;
		g["spread"] = gun.spread;
		g["weight"] = gun.mass;
		g["speed"] = gun.shot.speed;
		g["mass"] = gun.shot.mass;
		g["diameter"] = gun.shot.diameter;
		g["recoilless"] = gun.recoilless;
		g["harm"] = std::round(ballistics::harm(gun.shot, gun.shot.speed) * gun.pellets * 10) / 10; // what the page says of it
		g["pellets"] = gun.pellets;
	}
	// a spout fires as an automatic gun does, for as long as it's held (sprint 189)
	v["spouts"] = Json::Value(Json::objectValue);
	for (const auto &[item, spout] : o.table.spouts)
		v["spouts"][item]["rate"] = spout.rate;
	v["grenades"] = Json::Value(Json::arrayValue);
	for (const auto &[item, g] : o.table.grenades)
		v["grenades"].append(item);
	v["detonators"] = Json::Value(Json::arrayValue);
	for (const auto &[item, d] : o.table.detonators)
		v["detonators"].append(item);
	o.world.people.ui(player, "arms", json(v));
}

void Guns::step()
{
	const Clock::time_point now = Clock::now();
	for (RemotePlayer *player : o.world.env->getPlayers()) {
		PlayerSAO *sao = player->getPlayerSAO();
		if (!sao || player->getPeerId() == PEER_ID_INEXISTENT)
			continue;
		const std::string name = player->getName();
		if (auto r = m_reloading.find(name); r != m_reloading.end()) {
			// (put away, or another taken up: it isn't loaded)
			if (sao->getWieldIndex() != r->second.slot)
				m_reloading.erase(r);
			else if (now >= r->second.done) {
				m_reloading.erase(r);
				const auto gun = held(*sao);
				const bool each = gun && gun->first->loads == Loads::EACH;
				const bool put = gun && load(*sao, each ? 1 : gun->first->magazine);
				sao->tell(told::message({ .doing = told::Doing::STOPPED, .loaded = gun && ready(*sao, *gun->first, held(*sao)->second) > 0 }));
				if (each && put)
					reload(*sao); // and the next
			}
		}
		const std::string now_shown = shown(*sao);
		std::string &was = m_shown[name];
		if (now_shown != was) {
			was = now_shown;
			o.world.people.ui(player, "arms.held", now_shown);
		}
	}
}

std::optional<std::pair<const Gun *, ItemStack>> Guns::held(PlayerSAO &who) const
{
	ItemStack selected;
	const ItemStack stack = who.getWieldedItem(&selected);
	const auto gun = o.table.guns.find(stack.name);
	if (gun == o.table.guns.end())
		return std::nullopt;
	return std::make_pair(&gun->second, stack);
}

u32 Guns::carried(PlayerSAO &who, const std::string &round) const
{
	const InventoryList *main = who.getInventory()->getList("main");
	u32 out = 0;
	for (u32 i = 0; main && i < main->getSize(); i++)
		if (main->getItem(i).name == round)
			out += main->getItem(i).count;
	return out;
}

bool Guns::load(PlayerSAO &who, u16 most)
{
	auto gun = held(who);
	if (!gun)
		return false;
	auto &[spec, stack] = *gun;
	const u16 loaded = loadedIn(stack);
	const u16 wanted = std::min<u16>(spec->magazine - std::min(loaded, spec->magazine), most);
	u16 taken = endless(o.world, who) ? wanted : 0;
	InventoryList *main = who.getInventory()->getList("main");
	for (u32 i = 0; main && i < main->getSize() && taken < wanted; i++) {
		ItemStack s = main->getItem(i);
		if (s.name != spec->round)
			continue;
		const ItemStack took = s.takeItem(wanted - taken);
		taken += took.count;
		main->changeItem(i, s);
	}
	if (!taken)
		return false;
	stack.metadata.setString(LOADED, std::to_string(loaded + taken));
	who.setWieldedItem(stack);
	o.world.people.inventory(who.getPlayer(), true);
	return true;
}

std::string Guns::shown(PlayerSAO &who) const
{
	auto gun = held(who);
	if (!gun)
		return "null";
	auto &[spec, stack] = *gun;
	Json::Value v;
	v["gun"] = stack.name;
	v["loaded"] = spec->action == Action::DRAW ? std::min<u16>(ready(who, *spec, stack), 1) : loadedIn(stack);
	v["magazine"] = spec->magazine;
	v["endless"] = endless(o.world, who);
	v["carried"] = carried(who, spec->round);
	v["reloading"] = m_reloading.count(who.getPlayer()->getName()) > 0;
	return json(v);
}

namespace {

std::string json(const Json::Value &v)
{
	Json::StreamWriterBuilder w;
	w["indentation"] = "";
	return Json::writeString(w, v);
}

bool endless(engine::World &world, PlayerSAO &who)
{
	return world.people.creative(&who);
}

void spend(engine::World &world, PlayerSAO &who, const std::string &round)
{
	InventoryList *main = who.getInventory()->getList("main");
	for (u32 i = 0; main && !endless(world, who) && i < main->getSize(); i++) {
		ItemStack s = main->getItem(i);
		if (s.name != round)
			continue;
		s.takeItem(1);
		main->changeItem(i, s);
		return;
	}
}

u16 loadedIn(const ItemStack &stack)
{
	const std::string &v = stack.metadata.getString(LOADED);
	return v.empty() ? 0 : (u16)std::stoul(v);
}


} // namespace

} // namespace arms
