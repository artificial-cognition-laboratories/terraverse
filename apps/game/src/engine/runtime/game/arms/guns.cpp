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
constexpr float KICK = 0.5f;         // degrees the view's raised for each kg·m/s a round throws out
std::string json(const Json::Value &v);
u16 loadedIn(const ItemStack &stack);
} // namespace

void Guns::fire(PlayerSAO &who, v3f dir, std::optional<v3f> from)
{
	const std::string name = who.getPlayer()->getName();
	auto gun = held(who);
	if (!gun || m_reloading.count(name) || !(dir.getLengthSQ() > 0.5f && dir.getLengthSQ() < 2))
		return;
	auto &[spec, stack] = *gun;
	const u16 loaded = loadedIn(stack);
	if (!loaded)
		return;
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
	m_fired[name] = now;
	stack.metadata.setString(LOADED, std::to_string(loaded - 1));
	who.setWieldedItem(stack);
	dir.normalize();
	const v3f muzzle = from.value_or(who.getEyePosition() / BS + dir * MUZZLE);
	// a gun with effects of its own: its flash at the muzzle of the gun in their hands (the clients put an effect
	// held by a figure at the far end of what it holds), each shot's tracer flown to where it landed (Bullets)
	const bool own = spec->muzzle_effect || spec->tracer_effect || spec->impact_effect;
	if (spec->muzzle_effect)
		o.bullets.flash(*spec->muzzle_effect, who.getId());
	else
		o.effects.muzzle(muzzle, dir);
	if (spec->sound)
		o.effects.report(*spec->sound, muzzle);
	for (u16 k = 0; k < spec->pellets; k++) {
		// (seen flying, it lands when it's seen to arrive: Bullets)
		const Shots::Hit hit = o.shots.fire(muzzle, ballistics::strayed(dir, cone, m_random), spec->shot, &who,
				own ? Shots::Seen::Unseen : Shots::Seen::Traced, own ? Shots::Landing::LATER : Shots::Landing::NOW);
		if (own)
			o.bullets.fly(muzzle, hit, spec->shot, who.getId(), spec->tracer_effect, spec->impact_effect);
	}
}

void Guns::reload(PlayerSAO &who)
{
	const std::string name = who.getPlayer()->getName();
	auto gun = held(who);
	if (!gun || m_reloading.count(name))
		return;
	auto &[spec, stack] = *gun;
	if (loadedIn(stack) >= spec->magazine || !carried(who, spec->round))
		return;
	if (spec->reload_sound)
		o.effects.report(*spec->reload_sound, who.getBasePosition() / BS + v3f(0, 1.2f, 0));
	m_reloading[name] = { Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<float>(spec->reload)), who.getWieldIndex() };
}

void Guns::tell(RemotePlayer *player) const
{
	Json::Value v;
	v["guns"] = Json::Value(Json::objectValue);
	for (const auto &[item, gun] : o.table.guns) {
		v["guns"][item]["rate"] = gun.rate;
		v["guns"][item]["auto"] = gun.automatic;
		v["guns"][item]["magazine"] = gun.magazine;
		v["guns"][item]["reload"] = gun.reload;
		v["guns"][item]["round"] = gun.round;
		v["guns"][item]["spread"] = gun.spread;
		v["guns"][item]["mass"] = gun.shot.mass;
		v["guns"][item]["speed"] = gun.shot.speed;
		v["guns"][item]["pellets"] = gun.pellets;
		v["guns"][item]["kick"] = KICK * gun.shot.mass * gun.shot.speed * gun.pellets; // its recoil, from what it throws out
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
				load(*sao);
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

void Guns::load(PlayerSAO &who)
{
	auto gun = held(who);
	if (!gun)
		return;
	auto &[spec, stack] = *gun;
	const u16 loaded = loadedIn(stack);
	InventoryList *main = who.getInventory()->getList("main");
	u16 wanted = spec->magazine - loaded, taken = 0;
	for (u32 i = 0; main && i < main->getSize() && taken < wanted; i++) {
		ItemStack s = main->getItem(i);
		if (s.name != spec->round)
			continue;
		const ItemStack took = s.takeItem(wanted - taken);
		taken += took.count;
		main->changeItem(i, s);
	}
	if (!taken)
		return;
	stack.metadata.setString(LOADED, std::to_string(loaded + taken));
	who.setWieldedItem(stack);
	o.world.people.inventory(who.getPlayer(), true);
}

std::string Guns::shown(PlayerSAO &who) const
{
	auto gun = held(who);
	if (!gun)
		return "null";
	auto &[spec, stack] = *gun;
	Json::Value v;
	v["gun"] = stack.name;
	v["loaded"] = loadedIn(stack);
	v["magazine"] = spec->magazine;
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

u16 loadedIn(const ItemStack &stack)
{
	const std::string &v = stack.metadata.getString(LOADED);
	return v.empty() ? 0 : (u16)std::stoul(v);
}


} // namespace

} // namespace arms
