// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/game/arms/guns.h"

#include "src/server/app/server.h"
#include "src/server/game/arms/effects.h"
#include "src/server/game/arms/shots.h"
#include "src/server/game/arms/table.h"
#include "src/server/players/player_sao.h"
#include "src/server/world/state/environment/serverenvironment.h"
#include "src/shared/game/objects/remoteplayer.h"
#include "src/shared/game/items/inventory.h"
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
// `dir` strayed at random up to `degrees`.
v3f strayed(v3f dir, float degrees, std::mt19937 &random);
} // namespace

void Guns::fire(PlayerSAO &who, v3f dir)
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
	m_fired[name] = now;
	stack.metadata.setString(LOADED, std::to_string(loaded - 1));
	who.setWieldedItem(stack);
	dir.normalize();
	const v3f muzzle = who.getEyePosition() / BS + dir * MUZZLE;
	o.effects.muzzle(muzzle, dir);
	for (u16 k = 0; k < spec->pellets; k++)
		o.shots.fire(muzzle, strayed(dir, spec->spread, m_random), spec->shot, &who, Shots::Seen::Traced);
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
		v["guns"][item]["kick"] = KICK * gun.shot.mass * gun.shot.speed * gun.pellets; // its recoil, from what it throws out
	}
	v["grenades"] = Json::Value(Json::arrayValue);
	for (const auto &[item, g] : o.table.grenades)
		v["grenades"].append(item);
	v["detonators"] = Json::Value(Json::arrayValue);
	for (const auto &[item, d] : o.table.detonators)
		v["detonators"].append(item);
	o.server->setUi(player, "arms", json(v));
}

void Guns::step()
{
	const Clock::time_point now = Clock::now();
	for (RemotePlayer *player : o.server->getEnv().getPlayers()) {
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
			o.server->setUi(player, "arms.held", now_shown);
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
	o.server->SendInventory(who.getPlayer(), true);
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

v3f strayed(v3f dir, float degrees, std::mt19937 &random)
{
	if (degrees <= 0)
		return dir;
	// a point in a disc across the way it's aimed, as far out as the cone's edge
	const v3f side = std::fabs(dir.Y) < 0.99f ? dir.crossProduct(v3f(0, 1, 0)).normalize() : v3f(1, 0, 0);
	const v3f up = side.crossProduct(dir).normalize();
	std::uniform_real_distribution<float> turn(0, 2 * (float)M_PI), out(0, 1);
	const float r = std::tan(degrees * (float)M_PI / 180) * std::sqrt(out(random)), a = turn(random);
	return (dir + side * (r * std::cos(a)) + up * (r * std::sin(a))).normalize();
}

} // namespace

} // namespace arms
