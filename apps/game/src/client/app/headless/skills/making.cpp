// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// How things are made: looked up, made in the grid, fired in an oven (having.h).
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
constexpr size_t MANY = 12;


Json::Value counted(const std::map<std::string, int> &these)
{
	Json::Value v(Json::objectValue);
	for (const auto &[item, count] : these)
		v[saidOf(item)] = count;
	return v;
}

// What a recipe takes in all, by what it asks for.
std::map<std::string, int> takesOf(const Cookbook::Recipe &r)
{
	std::map<std::string, int> out;
	for (const std::string &t : r.takes)
		if (!t.empty())
			out[t]++;
	return out;
}

class Recipes : public Skill
{
public:
	Recipes(const With &with, std::optional<std::string> item, bool can) : m_with(with), m_book(with.client, with.told), m_item(std::move(item)), m_can(can) {}
	Stepped step(const Now &now) override
	{
		const Cookbook::Book *book = m_book.open();
		if (!book)
			return (m_waited += now.dt) > COMES ? failed({ "unknown", "the world didn't say how things are made" }) : Stepped{};
		const std::map<std::string, int> has = Cookbook::has(m_with.things);
		Json::Value v;
		v["recipes"] = Json::Value(Json::arrayValue);
		int count = 0;
		std::vector<const Cookbook::Recipe *> grid;
		if (m_item)
			grid = Cookbook::making(book->grid, *m_item);
		else
			for (const Cookbook::Recipe &r : book->grid)
				grid.push_back(&r);
		for (const Cookbook::Recipe *r : grid) {
			const Cookbook::Filled filled = m_book.fill(*r, has, 1);
			if (m_can && !filled.missing.empty())
				continue;
			if (++count > (int)MANY)
				continue;
			Json::Value one;
			one["makes"] = r->makes.item;
			one["count"] = r->makes.count;
			one["takes"] = counted(takesOf(*r));
			one["where"] = r->bench() ? "a workbench" : "in hand";
			one["can"] = filled.missing.empty();
			if (!filled.missing.empty())
				one["missing"] = counted(filled.missing);
			v["recipes"].append(one);
		}
		if (m_item)
			for (const Cookbook::Fire *f : Cookbook::making(book->fires, *m_item)) {
				if (++count > (int)MANY)
					continue;
				Json::Value one;
				one["makes"] = f->makes.item;
				one["count"] = f->makes.count;
				one["takes"][saidOf(f->takes)] = 1;
				one["where"] = "a " + f->in;
				one["seconds"] = f->seconds;
				v["recipes"].append(one);
			}
		v["count"] = count;
		return finished(v);
	}

private:
	With m_with;
	Cookbook m_book;
	std::optional<std::string> m_item;
	bool m_can;
	float m_waited = 0;
};

/*
	Made in the grid: the recipe laid out slot by slot from what it has, made, and taken; at a bench when the pattern's
	bigger than its own two by two. What was in the grid goes back first, and what's left in it after.
*/
class Crafting : public Skill
{
public:
	Crafting(const With &with, std::string item, int count) : m_with(with), m_book(with.client, with.told), m_said(std::move(item)), m_count(count) {}

	Stepped step(const Now &now) override
	{
		Things &things = m_with.things;
		if (m_waiting) {
			m_since += now.dt;
			if (m_waiting())
				m_waiting = nullptr;
			else if (m_since > ANSWERS)
				return failed({ "refused", "the grid didn't take it: is there room for what's made?", sofar() });
			else
				return idle(now);
		}
		if (!m_recipe) {
			const Cookbook::Book *book = m_book.open();
			if (!book)
				return (m_since += now.dt) > COMES ? failed({ "unknown", "the world didn't say how things are made" }) : idle(now);
			if (std::optional<Refusal> no = pick(*book))
				return failed(*no);
			if (m_recipe->bench())
				m_opening.emplace(m_with, std::make_unique<Which>(m_with, stationsOf(m_with.client, { "crafting" })), std::vector<std::string>{ "crafting" });
		}
		if (m_opening) {
			if (std::optional<Stepped> going = m_opening->step(now)) {
				if (going->end && going->end->failed && going->end->failed->code == "unknown_place")
					going->end->failed = Refusal{ "needs_bench", "it takes a workbench, and it knows of none near here: make one, and place it" };
				return *going;
			}
			m_opening.reset();
		}
		if (!m_laying) {
			// whatever's in the grid, back where it came from
			if (std::optional<Stepped> clearing = clear(now))
				return *clearing;
			if (m_made >= m_count)
				return done();
			const std::map<std::string, int> has = Cookbook::has(things);
			const int each = m_recipe->makes.count, most = std::max<int>(1, m_with.client.getItemDefManager()->get(m_recipe->makes.item).stack_max / each);
			m_times = std::min((m_count - m_made + each - 1) / each, most);
			const Cookbook::Filled filled = m_book.fill(*m_recipe, has, m_times);
			if (!filled.missing.empty()) {
				if (m_times == 1 || m_made > 0) {
					Json::Value more = sofar();
					more["missing"] = counted(filled.missing);
					return failed({ "missing", "it hasn't what it takes", more });
				}
				// as many as there's enough for
				while (m_times > 1 && !m_book.fill(*m_recipe, has, m_times).missing.empty())
					m_times--;
				m_count = std::min(m_count, m_times * each);
				if (!m_book.fill(*m_recipe, has, m_times).missing.empty())
					return failed({ "missing", "it hasn't what it takes" });
			}
			m_slots = m_book.fill(*m_recipe, has, m_times).slots;
			m_laying = true;
		}
		for (size_t i = 0; i < m_slots.size(); i++) {
			if (m_slots[i].empty())
				continue;
			const bool kept = std::find(m_recipe->tools.begin(), m_recipe->tools.end(), m_recipe->takes[i]) != m_recipe->tools.end();
			const int slot = m_recipe->slot(i), needs = kept ? 1 : m_times;
			const auto there = [&things, slot] {
				const InventoryList *craft = things.list(List::CRAFT);
				return craft && (u32)slot < craft->getSize() ? (int)craft->getItem(slot).count : 0;
			};
			const int is = there();
			if (is >= needs)
				continue;
			const int from = things.slotOf(m_slots[i]);
			if (from < 0)
				return failed({ "missing", "it ran out of " + m_slots[i], sofar() });
			const int some = std::min<int>(needs - is, things.list(List::MAIN)->getItem(from).count);
			if (const std::optional<std::string> why = things.move({ .from = List::MAIN, .to = List::CRAFT, .from_slot = from, .to_slot = slot, .count = some }))
				return failed({ "refused", *why, sofar() });
			return wait(now, [there, is] { return there() > is; });
		}
		// laid out: made
		m_laying = false;
		const std::string item = m_recipe->makes.item;
		const int had = things.count(item);
		things.craft(m_times);
		m_made += m_times * m_recipe->makes.count;
		return wait(now, [&things, item, had] { return things.count(item) > had; });
	}
	Json::Value sofar() const override
	{
		Json::Value v;
		if (m_recipe)
			v["item"] = m_recipe->makes.item;
		v["made"] = m_made;
		return v;
	}

private:
	std::optional<Refusal> pick(const Cookbook::Book &book)
	{
		const std::vector<const Cookbook::Recipe *> all = Cookbook::making(book.grid, m_said);
		if (all.empty()) {
			const bool fired = !Cookbook::making(book.fires, m_said).empty();
			return Refusal{ fired ? "needs_fire" : "unknown_recipe", fired ? m_said + " is made in an oven: smelt" : "nothing it knows how to make is called " + m_said };
		}
		const std::map<std::string, int> has = Cookbook::has(m_with.things);
		for (const Cookbook::Recipe *r : all)
			if (m_book.fill(*r, has, 1).missing.empty() && (!m_recipe || (m_recipe->bench() && !r->bench())))
				m_recipe = *r;
		if (m_recipe)
			return std::nullopt;
		// the one it's nearest to
		const Cookbook::Recipe *best = all.front();
		size_t short_of = SIZE_MAX;
		for (const Cookbook::Recipe *r : all)
			if (const size_t n = m_book.fill(*r, has, 1).missing.size(); n < short_of)
				short_of = n, best = r;
		Refusal no{ "missing", "it hasn't what " + best->makes.item + " takes" };
		no.more["item"] = best->makes.item;
		no.more["takes"] = counted(takesOf(*best));
		no.more["missing"] = counted(m_book.fill(*best, has, 1).missing);
		no.more["where"] = best->bench() ? "a workbench" : "in hand";
		return no;
	}
	std::optional<Stepped> clear(const Now &now)
	{
		Things &things = m_with.things;
		const InventoryList *craft = things.list(List::CRAFT);
		for (u32 i = 0; craft && i < craft->getSize(); i++)
			if (!craft->getItem(i).empty()) {
				if (const std::optional<std::string> why = things.move({ .from = List::CRAFT, .to = List::MAIN, .from_slot = (int)i }))
					return failed({ "refused", *why, sofar() });
				return wait(now, [&things, i] { return things.list(List::CRAFT)->getItem(i).empty(); });
			}
		return std::nullopt;
	}
	Stepped wait(const Now &now, std::function<bool()> till)
	{
		m_waiting = std::move(till);
		m_since = 0;
		return idle(now);
	}
	Stepped done()
	{
		if (m_with.things.station())
			m_with.things.shut();
		Json::Value v = sofar();
		v["outcome"] = "made";
		v["has"] = m_with.things.count(m_recipe->makes.item);
		return finished(v);
	}

	With m_with;
	Cookbook m_book;
	std::string m_said;
	int m_count, m_made = 0, m_times = 1;
	std::optional<Cookbook::Recipe> m_recipe;
	std::optional<Opening> m_opening;
	std::vector<std::string> m_slots;
	bool m_laying = false;
	std::function<bool()> m_waiting;
	float m_since = 0; // s
};

} // namespace

std::unique_ptr<Skill> recipes(Args &args, const With &with, const Now &)
{
	const std::optional<std::string> item = args.text("item");
	const bool can = args.flag("can").value_or(!item);
	args.done();
	return std::make_unique<Recipes>(with, item, can);
}

std::unique_ptr<Skill> craft(Args &args, const With &with, const Now &)
{
	const std::optional<std::string> item = args.text("item");
	const int count = (int)args.number("count", 1, 999).value_or(1);
	args.done();
	if (!item)
		throw Refusal{ "bad_args", "craft needs item: what to make" };
	return std::make_unique<Crafting>(with, *item, count);
}

} // namespace headless::skills
