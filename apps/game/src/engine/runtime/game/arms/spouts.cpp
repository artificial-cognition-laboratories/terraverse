// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/spouts.h"

#include "src/server/server.h"
#include "src/engine/runtime/game/arms/shots.h"
#include "src/engine/runtime/game/arms/table.h"
#include "src/engine/runtime/game/effects/played.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "library/universe/arms/src/ballistics.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/platform/system/debug.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include <algorithm>
#include <cmath>
#include <json/json.h>

namespace arms {

namespace {
const char *const TANK = "tank"; // litres in it: its item's metadata
constexpr float SLACK = 0.8f;    // of a spout's interval: drops bunch on the network
constexpr float MUZZLE = 0.6f;   // m ahead of the eyes a drop leaves from
constexpr float STEP = 1 / 60.f; // s each step of a drop's flight
constexpr float MOST_TIME = 6;   // s a drop's followed at most
constexpr int REACH = 2;         // nodes round them a tank's filled from
std::string json(const Json::Value &v);
float inTank(const ItemStack &stack);
} // namespace

bool Spouts::holds(PlayerSAO &who) const
{
	ItemStack stack;
	return held(who, &stack) != nullptr;
}

void Spouts::pour(PlayerSAO &who, v3f dir)
{
	ItemStack stack;
	const Spout *spout = held(who, &stack);
	const float left = spout ? inTank(stack) : 0;
	if (!spout || left + 1e-4f < spout->litres || !(dir.getLengthSQ() > 0.5f && dir.getLengthSQ() < 2))
		return;
	const std::string name = who.getPlayer()->getName();
	const Clock::time_point now = Clock::now();
	if (const auto last = m_poured.find(name); last != m_poured.end() &&
			std::chrono::duration<float>(now - last->second).count() < SLACK / spout->rate)
		return;
	m_poured[name] = now;
	stack.metadata.setString(TANK, std::to_string(std::max(left - spout->litres, 0.f)));
	who.setWieldedItem(stack);

	dir = ballistics::strayed(v3f(dir).normalize(), spout->spread, m_random);
	launch(*spout, who.getEyePosition() / BS + dir * MUZZLE, dir);
}

bool Spouts::loose(const std::string &item, v3f from, v3f dir)
{
	const auto spout = o.table.spouts.find(item);
	if (spout == o.table.spouts.end())
		return false;
	launch(spout->second, from, v3f(dir).normalize());
	return true;
}

void Spouts::launch(const Spout &spout, v3f from, v3f dir)
{
	const matter::Matter &table = serverMatter(o.server->world()).table;
	const std::optional<std::vector<Part>> parts = made(table, spout.matter);
	FATAL_ERROR_IF(!parts, "arms: a spout pours matter Arms::boot should have refused");
	// a drop is its litres as a ball of the liquid: each part takes its share of the mass, and its room by its density
	double room = 0; // m³ a kg of it fills
	for (const Part &p : *parts)
		room += p.share / table.substances()[p.substance].density_liquid;
	const float mass = (float)(spout.litres / 1000 / room);
	std::vector<std::pair<size_t, double>> moles;
	for (const Part &p : *parts)
		moles.push_back({ p.substance, mass * p.share * 1000 / table.substances()[p.substance].molar_mass });
	const float diameter = 2 * std::cbrt(3 * spout.litres / 1000 / (4 * (float)M_PI));
	m_drops.push_back({ from, dir * spout.speed, std::move(moles), spout.kelvin, diameter, mass });
	if (spout.effect && o.played)
		o.played->play({ .name = *spout.effect, .at = from, .dir = dir, .velocity = dir * spout.speed });
}

void Spouts::fill(PlayerSAO &who)
{
	ItemStack stack;
	const Spout *spout = held(who, &stack);
	if (!spout || inTank(stack) >= spout->tank)
		return;
	bool near = o.server->checkPriv(who.getPlayer()->getName(), "core:creative");
	const v3s16 feet = floatToInt(who.getBasePosition(), BS);
	const NodeDefManager *ndef = o.server->ndef();
	Map &map = o.server->getEnv().getMap();
	for (s16 x = -REACH; x <= REACH && !near; x++)
		for (s16 y = -REACH; y <= REACH + 1 && !near; y++)
			for (s16 z = -REACH; z <= REACH && !near; z++) {
				const ContentFeatures &f = ndef->get(map.getNode(feet + v3s16(x, y, z)));
				near = f.liquid_type != LIQUID_NONE && f.matter && f.matter->matter == spout->matter;
			}
	if (!near)
		return;
	stack.metadata.setString(TANK, std::to_string(spout->tank));
	who.setWieldedItem(stack);
}

void Spouts::step(float dtime)
{
	// what each holds, to their HUD
	for (RemotePlayer *player : o.server->getEnv().getPlayers()) {
		PlayerSAO *sao = player->getPlayerSAO();
		if (!sao || player->getPeerId() == PEER_ID_INEXISTENT)
			continue;
		const std::string now = shown(*sao);
		if (std::string &was = m_shown[player->getName()]; now != was) {
			was = now;
			o.server->setUi(player, "arms.spout", now);
		}
	}
	if (m_drops.empty())
		return;
	ServerMatter &matter = serverMatterStarted(o.server->world());
	for (size_t i = 0; i < m_drops.size();) {
		Drop &d = m_drops[i];
		std::optional<Landing> landed;
		for (float t = 0; t < dtime && !landed && d.age < MOST_TIME; t += STEP, d.age += STEP) {
			const Air air = airAt(o.server, d.at.Y);
			const ballistics::Flight next = ballistics::step({ d.at, d.vel }, Shot{ 0, d.mass, d.diameter }, air.rho, air.gravity, STEP);
			landed = meets(d.at, next.pos);
			d.at = next.pos;
			d.vel = next.vel;
		}
		if (landed) {
			for (const auto &[substance, moles] : d.moles)
				matter.world->pour({ landed->at.X, landed->at.Y, landed->at.Z }, substance, moles, d.kelvin);
			if (landed->on)
				struck(*landed->on, d);
		}
		if (landed || d.age >= MOST_TIME) {
			m_drops[i] = m_drops.back();
			m_drops.pop_back();
		} else {
			i++;
		}
	}
}

std::optional<std::vector<Spouts::Part>> Spouts::made(const matter::Matter &table, const std::string &matter)
{
	const auto &all = table.substances();
	if (const auto s = std::find_if(all.begin(), all.end(), [&](const matter::Substance &s) { return s.id == matter; }); s != all.end())
		return std::vector<Part>{ { size_t(s - all.begin()), 1.0 } };
	const auto &rocks = table.rocks();
	const auto r = std::find_if(rocks.begin(), rocks.end(), [&](const matter::RockKind &r) { return r.id == matter; });
	if (r == rocks.end())
		return std::nullopt;
	std::vector<Part> out;
	for (const auto &m : r->minerals)
		out.push_back({ m.substance, m.share });
	return out;
}

void Spouts::struck(v3s16 on, const Drop &d)
{
	sandbox::WorldMatter &world = *serverMatterStarted(o.server->world()).world;
	const sandbox::Pos at{ on.X, on.Y, on.Z };
	const double was = world.temperature(at);
	if (d.kelvin > was) {
		world.heat(at, d.kelvin); // hot, a spark: its surface brought to it, so lava sets wood alight
		return;
	}
	// cooler: the heat it takes warming to what it struck, and boiling off it if that's past its boiling point
	const auto &all = serverMatter(o.server->world()).table.substances();
	double joules = 0;
	for (const auto &[substance, moles] : d.moles) {
		const matter::Substance &s = all[substance];
		const double kg = moles * s.molar_mass / 1000;
		joules += kg * s.heat_capacity * (was - d.kelvin);
		if (s.boil && was > *s.boil)
			joules += moles * s.vaporization * 1000;
	}
	world.warm(at, -joules);
}

const Spout *Spouts::held(PlayerSAO &who, ItemStack *stack) const
{
	ItemStack selected;
	*stack = who.getWieldedItem(&selected);
	const auto spout = o.table.spouts.find(stack->name);
	return spout == o.table.spouts.end() ? nullptr : &spout->second;
}

std::optional<Spouts::Landing> Spouts::meets(v3f a, v3f b) const
{
	// in steps of a quarter node: a drop's step is rarely more than one
	const NodeDefManager *ndef = o.server->ndef();
	Map &map = o.server->getEnv().getMap();
	const int n = std::max(1, (int)std::ceil((b - a).getLength() * 4));
	v3s16 before = floatToInt(a, 1);
	for (int k = 1; k <= n; k++) {
		const v3s16 p = floatToInt(a + (b - a) * ((float)k / n), 1);
		if (p == before)
			continue;
		const MapNode node = map.getNode(p);
		if (node.getContent() == CONTENT_IGNORE)
			return std::nullopt; // into land not loaded: it's lost there
		const ContentFeatures &f = ndef->get(node);
		if (f.walkable || (f.matter && f.matter->loose))
			return Landing{ before, p }; // onto what's solid, or a pile (ash, sand)
		if (f.liquid_type != LIQUID_NONE)
			return Landing{ p, std::nullopt }; // into a liquid
		before = p;
	}
	return std::nullopt;
}

std::string Spouts::shown(PlayerSAO &who) const
{
	ItemStack stack;
	const Spout *spout = held(who, &stack);
	if (!spout)
		return "null";
	Json::Value v;
	v["spout"] = stack.name;
	v["litres"] = inTank(stack);
	v["tank"] = spout->tank;
	return json(v);
}

namespace {

std::string json(const Json::Value &v)
{
	Json::StreamWriterBuilder w;
	w["indentation"] = "";
	return Json::writeString(w, v);
}

float inTank(const ItemStack &stack)
{
	const std::string &v = stack.metadata.getString(TANK);
	return v.empty() ? 0 : stof(v); // (the engine's, locale-proof)
}



} // namespace

} // namespace arms
