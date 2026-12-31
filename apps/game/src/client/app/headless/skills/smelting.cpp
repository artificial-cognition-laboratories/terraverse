// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/hands/things.h"
#include "src/client/app/headless/skills/cookbook.h"
#include "src/client/app/headless/skills/having.h"
#include "src/client/app/headless/skills/names.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include <algorithm>
#include <cmath>

namespace headless::skills {

using namespace navigate;
using List = Things::List;

namespace {

constexpr float ANSWERS = 1.5f, COMES = 5; // s: for a thing asked of the server, and for its cookbook

/*
	Made by fire: what it's made of and fuel put in a kiln or a furnace, waited by till it's done, and taken out.
*/
class Smelting : public Skill
{
public:
	Smelting(const With &with, std::string item, int count, std::optional<std::string> fuel) :
		m_with(with), m_book(with.client, with.told), m_said(std::move(item)), m_asked_fuel(std::move(fuel)), m_count(count) {}

	Stepped step(const Now &now) override
	{
		Things &things = m_with.things;
		if (!m_fire) {
			const Cookbook::Book *book = m_book.open();
			if (!book)
				return (m_since += now.dt) > COMES ? failed({ "unknown", "the world didn't say how things are made" }) : idle(now);
			if (std::optional<Refusal> no = pick(*book))
				return failed(*no);
			m_opening.emplace(m_with, std::make_unique<Which>(m_with, stationsOf(m_with.client, { m_fire->in })), std::vector<std::string>{ m_fire->in });
		}
		if (m_opening) {
			if (std::optional<Stepped> going = m_opening->step(now)) {
				if (going->end && going->end->failed && going->end->failed->code == "unknown_place")
					going->end->failed = Refusal{ "needs_station", "it takes a " + m_fire->in + ", and it knows of none near here" };
				return *going;
			}
			m_opening.reset();
			m_since = 0;
		}
		const std::optional<Things::Station> open = things.station();
		if (!open)
			return failed({ "closed", "the " + m_fire->in + " was closed on it", sofar() });
		m_fired = open->fired;
		if (!m_laid) {
			m_laid = true;
			for (const auto &[item, count, to] : { std::tuple(m_from, m_count, List::FIRE_IN), std::tuple(m_fuel, m_fuels, List::FUEL) }) {
				int left = count;
				const InventoryList *main = things.list(List::MAIN);
				for (u32 i = 0; main && left > 0 && i < main->getSize(); i++)
					if (const ItemStack s = main->getItem(i); s.name == item) {
						const int some = std::min<int>(s.count, left);
						if (const std::optional<std::string> why = things.move({ .from = List::MAIN, .to = to, .from_slot = (int)i, .count = some }))
							return failed({ "refused", *why, sofar() });
						left -= some;
					}
			}
			return idle(now);
		}
		m_since += now.dt;
		const InventoryList *out = things.list(List::FIRE_OUT), *in = things.list(List::FIRE_IN);
		const int ready = out && out->getItem(0).name == m_fire->makes.item ? out->getItem(0).count : 0;
		const bool empty = in && in->getItem(0).empty();
		if (ready >= m_count * m_fire->makes.count || (m_since > 3 && empty) || m_since > m_count * m_fire->seconds * 1.3f + 10) {
			if (ready == 0)
				return failed({ "didnt_fire", "it went in, and nothing's come of it: is there fuel?", sofar() });
			if (!m_taken) {
				m_taken = ready;
				if (const std::optional<std::string> why = things.move({ .from = List::FIRE_OUT, .to = List::MAIN, .from_slot = 0 }))
					return failed({ "refused", *why, sofar() });
				m_since = 0;
				return idle(now);
			}
		}
		if (m_taken && (ready == 0 || m_since > ANSWERS)) {
			things.shut();
			Json::Value v = sofar();
			v["outcome"] = "made";
			return finished(v);
		}
		return idle(now);
	}
	Json::Value progress() const override { return sofar(); }
	Json::Value sofar() const override
	{
		Json::Value v;
		if (m_fire)
			v["item"] = m_fire->makes.item;
		v["made"] = m_taken;
		v["fired"] = place::round(m_fired);
		return v;
	}

private:
	std::optional<Refusal> pick(const Cookbook::Book &book)
	{
		// by what comes out, or by what goes in ("smelt iron ore")
		std::vector<const Cookbook::Fire *> all = Cookbook::making(book.fires, m_said);
		const std::map<std::string, int> has = Cookbook::has(m_with.things);
		for (const Cookbook::Fire &f : book.fires)
			for (const auto &[item, count] : has)
				if (m_book.is(item, f.takes) && (item == m_said || names::matches(item, m_said)))
					all.push_back(&f);
		if (all.empty())
			return Refusal{ "unknown_recipe", "nothing it knows of is made by fire from or into " + m_said };
		int have = 0;
		for (const Cookbook::Fire *f : all)
			for (const auto &[item, count] : has)
				if (count > have && m_book.is(item, f->takes))
					m_fire = *f, m_from = item, have = count;
		if (!m_fire) {
			Refusal no{ "missing", "it hasn't what " + all.front()->makes.item + " is made of" };
			no.more["missing"][saidOf(all.front()->takes)] = m_count;
			return no;
		}
		m_count = std::min(m_count, have);
		float best = 0;
		for (const Cookbook::Fuel &f : book.fuels)
			for (const auto &[item, count] : has) {
				if (item == m_from || !m_book.is(item, f.is) || (m_asked_fuel && item != *m_asked_fuel && !names::matches(item, *m_asked_fuel)))
					continue;
				if (const float burns = std::min(f.seconds * count, m_count * m_fire->seconds); burns > best) {
					best = burns;
					m_fuel = item;
					m_fuels = std::min(count, (int)std::ceil(m_count * m_fire->seconds / f.seconds));
				}
			}
		if (best > 0)
			return std::nullopt;
		m_fire.reset();
		Refusal no{ "no_fuel", "it has nothing that burns" };
		for (const Cookbook::Fuel &f : book.fuels)
			no.more["fuels"].append(saidOf(f.is));
		return no;
	}

	With m_with;
	Cookbook m_book;
	std::string m_said, m_from, m_fuel;
	std::optional<std::string> m_asked_fuel;
	int m_count, m_fuels = 0, m_taken = 0;
	std::optional<Cookbook::Fire> m_fire;
	std::optional<Opening> m_opening;
	bool m_laid = false;
	float m_since = 0, m_fired = 0;
};

} // namespace

std::unique_ptr<Skill> smelt(Args &args, const With &with, const Now &)
{
	const std::optional<std::string> item = args.text("item"), fuel = args.text("fuel");
	const int count = (int)args.number("count", 1, 99).value_or(1);
	args.done();
	if (!item)
		throw Refusal{ "bad_args", "smelt needs item: what's to come of it, or what's to go in" };
	return std::make_unique<Smelting>(with, *item, count, fuel);
}

} // namespace headless::skills
