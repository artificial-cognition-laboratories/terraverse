// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/having.h"
#include "src/client/app/headless/hands/things.h"
#include "src/client/app/headless/memories.h"
#include "src/client/app/headless/skills/cookbook.h"
#include "src/client/app/headless/skills/names.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/runtime/state/map/map.h"
#include <algorithm>

namespace headless::skills {

using namespace navigate;
using List = Things::List;

namespace {

constexpr float ANSWERS = 1.5f; // s the server has to do as it's asked
constexpr float SETTLES = 0.25f;


std::string kindOf(const ContentFeatures &f)
{
	if (f.storage > 0)
		return "storage";
	switch (f.station) {
	case ContentFeatures::Station::CRAFTING: return "crafting";
	case ContentFeatures::Station::KILN: return "kiln";
	case ContentFeatures::Station::FURNACE: return "furnace";
	default: return "";
	}
}

std::map<std::string, int> holdsOf(const Things &things, const std::vector<List> &lists)
{
	std::map<std::string, int> out;
	for (const List which : lists)
		if (const InventoryList *list = things.list(which))
			for (u32 i = 0; i < list->getSize(); i++)
				if (const ItemStack &s = list->getItem(i); !s.empty())
					out[s.name] += s.count;
	return out;
}

Json::Value listed(const std::map<std::string, int> &holds)
{
	Json::Value v(Json::objectValue);
	for (const auto &[item, count] : holds)
		v[item] = count;
	return v;
}

// One thing done with what it has, and what came of it looked for: done when `holds` says so, or refused after a while.
class Asked : public Skill
{
public:
	struct Opts
	{
		std::function<std::optional<Refusal>()> ask;
		std::function<bool()> holds;
		std::function<Json::Value()> says;
		std::string no; // why it might not have
		std::optional<Hands::Pressed> presses{}; // the once
	};
	explicit Asked(Opts o) : o(std::move(o)) {}
	Stepped step(const Now &now) override
	{
		if (!m_asked) {
			m_asked = true;
			if (std::optional<Refusal> no = o.ask())
				return failed(*no);
			return idle(now);
		}
		m_since += now.dt;
		if (o.presses && !m_pressed && m_since > SETTLES) {
			m_pressed = true;
			Stepped s = idle(now);
			s.hands = o.presses;
			return s;
		}
		if ((!o.presses || m_pressed) && o.holds())
			return finished(o.says());
		return m_since > ANSWERS ? failed({ "refused", o.no }) : idle(now);
	}

private:
	Opts o;
	bool m_asked = false, m_pressed = false;
	float m_since = 0; // s
};

/*
	Things moved between it and a station, one stack at a time, each seen to have gone before the next. `from` and `to` are
	lists; what's moved is of one name, or all there is.
*/
class Moving : public Skill
{
public:
	struct Opts
	{
		With with;
		std::unique_ptr<Opening> opening; // none: nothing needs one
		std::vector<List> from;
		List to;
		std::string item; // "": everything
		int count = 0;    // 0: all of it
		const char *outcome;
		bool leaves = true; // the station shut after
	};
	explicit Moving(Opts o) : o(std::move(o)) {}

	Stepped step(const Now &now) override
	{
		if (o.opening) {
			if (std::optional<Stepped> going = o.opening->step(now))
				return *going;
			o.opening.reset();
		}
		Things &things = o.with.things;
		if (!things.list(o.to))
			return end(now, Refusal{ "wrong_station", std::string("what's open has no ") + Things::nameOf(o.to) });
		if (m_waits) {
			m_since += now.dt;
			const int left = things.list(m_move.from) ? (int)things.list(m_move.from)->getItem(m_move.from_slot).count : 0;
			if (left < m_had) {
				m_moved[m_item] += m_had - left;
				m_waits = false;
			} else if (m_since > ANSWERS) {
				m_waits = false;
				m_stuck = true;
			} else {
				return idle(now);
			}
		}
		const int moved = total();
		if (!m_stuck && (o.count == 0 || moved < o.count))
			for (const List which : o.from) {
				const InventoryList *list = things.list(which);
				for (u32 i = 0; list && i < list->getSize(); i++) {
					const ItemStack &s = list->getItem(i);
					if (s.empty() || (!o.item.empty() && !names::matches(s.name, o.item) && s.name != o.item))
						continue;
					m_move = { .from = which, .to = o.to, .from_slot = (int)i, .count = o.count == 0 ? s.count : std::min<int>(s.count, o.count - moved) };
					m_had = s.count;
					m_item = s.name;
					if (const std::optional<std::string> why = things.move(m_move))
						return end(now, Refusal{ "refused", *why });
					m_waits = true;
					m_since = 0;
					return idle(now);
				}
			}
		if (moved == 0)
			return end(now, m_stuck ? Refusal{ "no_room", "there's no room for it, or it can't go there" }
									: Refusal{ "nothing_there", o.item.empty() ? "there's nothing in it" : "there's no " + o.item + " in it" });
		return end(now, std::nullopt);
	}
	Json::Value sofar() const override
	{
		Json::Value v;
		v["moved"] = listed(m_moved);
		return v;
	}

private:
	int total() const
	{
		int n = 0;
		for (const auto &[item, count] : m_moved)
			n += count;
		return n;
	}
	Stepped end(const Now &now, std::optional<Refusal> why)
	{
		Things &things = o.with.things;
		Json::Value v = sofar();
		if (const std::optional<Things::Station> open = things.station(); open && open->kind != "crafting") {
			const std::map<std::string, int> holds = holdsOf(things, { List::STORE, List::FIRE_IN, List::FUEL, List::FIRE_OUT });
			v["holds"] = listed(holds);
			o.with.memories.looked(open->at, o.with.client.ndef()->get(o.with.client.getEnv().getMap().getNode(open->at)).name, holds);
		}
		if (o.leaves)
			things.shut();
		(void)now;
		if (why) {
			for (const std::string &key : v.getMemberNames())
				why->more[key] = v[key];
			return failed(*why);
		}
		v["outcome"] = o.outcome;
		return finished(v);
	}

	Opts o;
	Things::Move m_move;
	std::map<std::string, int> m_moved;
	std::string m_item;
	int m_had = 0;
	bool m_waits = false, m_stuck = false;
	float m_since = 0; // s
};

std::unique_ptr<Opening> openingOf(const std::optional<Args::At> &at, const std::optional<std::string> &what, const With &with)
{
	const std::vector<std::string> kinds = { "storage", "kiln", "furnace" };
	if (at || what)
		return std::make_unique<Opening>(with, whichBlock(at, what, with), kinds);
	if (with.things.station())
		return std::make_unique<Opening>(with, nullptr, kinds);
	return std::make_unique<Opening>(with, std::make_unique<Which>(with, stationsOf(with.client, { "storage" })), kinds);
}

} // namespace

std::vector<u16> stationsOf(Client &client, const std::vector<std::string> &kinds)
{
	const NodeDefManager &ndef = *client.ndef();
	std::vector<u16> out;
	for (u32 id = 0; id < ndef.size(); id++)
		if (std::find(kinds.begin(), kinds.end(), kindOf(ndef.get((content_t)id))) != kinds.end())
			out.push_back((u16)id);
	return out;
}

bool Opening::right(const Things::Station &open) const
{
	return (!m_which || (m_at && open.at == *m_at)) && std::find(m_kinds.begin(), m_kinds.end(), open.kind) != m_kinds.end();
}

std::optional<Stepped> Opening::step(const Now &now)
{
	const std::optional<Things::Station> open = m_with.things.station();
	if (open && right(*open)) {
		m_at = open->at;
		// (its things may come a moment after it's opened)
		const bool known = open->kind == "crafting" || m_with.things.list(open->kind == "storage" ? List::STORE : List::FIRE_IN);
		if (known)
			return std::nullopt;
	}
	if (!m_which)
		return open ? failed({ "wrong_station", "what's open is a " + open->kind + ", not that" }) : failed({ "none_open", "nothing's open: say which, with at or what" });
	if (!m_at) {
		const auto found = m_which->ask(now.state.foot, {});
		if (!found)
			return idle(now);
		std::string kinds;
		for (const std::string &kind : m_kinds)
			kinds += (kinds.empty() ? "" : " or ") + kind;
		if (!*found)
			return failed({ "unknown_place", "it knows of no " + kinds + " near here" });
		const ContentFeatures &f = m_with.client.ndef()->get(m_with.client.getEnv().getMap().getNode(**found));
		if (std::find(m_kinds.begin(), m_kinds.end(), kindOf(f)) == m_kinds.end())
			return failed({ "wrong_station", f.name + " isn't a " + kinds });
		m_at = *found;
		m_reach.emplace(blockAt(m_with, *m_at));
	}
	if (m_asked == 0) {
		if (std::optional<Stepped> going = m_reach->step(now))
			return going;
		m_asked += now.dt;
		return Stepped{ .keys = m_reach->steady(now), .hands = Hands::Pressed{ .use = true } };
	}
	if ((m_asked += now.dt) > ANSWERS)
		return failed({ "wouldnt_open", "it was used, and didn't open" });
	return idle(now);
}

std::unique_ptr<Skill> equip(Args &args, const With &with, const Now &)
{
	const std::optional<std::string> item = args.text("item");
	const std::optional<float> slot = args.number("slot", 0, 255);
	args.done();
	if (!!item + !!slot != 1)
		throw Refusal{ "bad_args", "equip needs item (a thing it has) or slot (of its first row)" };
	Things &things = with.things;
	const auto holding = [&things] {
		const InventoryList *main = things.list(List::MAIN);
		return main && (u32)things.held() < main->getSize() ? main->getItem(things.held()).name : std::string();
	};
	const auto says = [holding] {
		Json::Value v;
		v["outcome"] = "holding";
		v["holding"] = holding();
		return v;
	};
	if (slot)
		return std::make_unique<Asked>(Asked::Opts{ .ask = [&things, slot]() -> std::optional<Refusal> {
				const std::optional<std::string> why = things.hold((int)*slot);
				return why ? std::optional<Refusal>({ "cant_hold", *why }) : std::nullopt;
			}, .holds = [&things, slot] { return things.held() == (int)*slot; }, .says = says, .no = "it can't hold that" });
	const std::string name = names::carried(things, *with.client.getItemDefManager(), *item);
	// something that's worn is put on, not held (armour: sprint 205); it goes where it goes
	return std::make_unique<Asked>(Asked::Opts{ .ask = [&things, name]() -> std::optional<Refusal> {
			const int at = things.slotOf(name);
			const std::optional<std::string> why = at < 0 ? std::optional<std::string>("it's not in its slots") : things.wield(at);
			return why ? std::optional<Refusal>({ "cant_hold", *why }) : std::nullopt;
		}, .holds = [holding, name] { return holding() == name; }, .says = says, .no = "it can't hold that" });
}

std::unique_ptr<Skill> drop(Args &args, const With &with, const Now &)
{
	const std::optional<std::string> item = args.text("item");
	const int count = (int)args.number("count", 1, 65535).value_or(0);
	args.done();
	if (!item)
		throw Refusal{ "bad_args", "drop needs item: a thing it has" };
	const std::string name = names::carried(with.things, *with.client.getItemDefManager(), *item);
	Things &things = with.things;
	const int had = things.count(name), let = count == 0 ? had : std::min(count, had);
	return std::make_unique<Asked>(Asked::Opts{ .ask = [&things, name, let]() -> std::optional<Refusal> {
			int left = let;
			const InventoryList *main = things.list(List::MAIN);
			for (u32 i = 0; main && left > 0 && i < main->getSize(); i++)
				if (const ItemStack s = main->getItem(i); s.name == name) {
					const int some = std::min<int>(s.count, left);
					if (const std::optional<std::string> why = things.move({ .from = List::MAIN, .to = List::GROUND, .from_slot = (int)i, .count = some }))
						return Refusal{ "refused", *why };
					left -= some;
				}
			return std::nullopt;
		}, .holds = [&things, name, had, let] { return things.count(name) <= had - let; },
		.says = [name, let] {
			Json::Value v;
			v["outcome"] = "dropped";
			v["item"] = name;
			v["count"] = let;
			return v;
		}, .no = "it wouldn't let go of it" });
}

std::unique_ptr<Skill> consume(Args &args, const With &with, const Now &)
{
	const std::optional<std::string> item = args.text("item");
	args.done();
	if (!item)
		throw Refusal{ "bad_args", "consume needs item: a thing it has" };
	const std::string name = names::carried(with.things, *with.client.getItemDefManager(), *item);
	if (itemgroup_get(with.client.getItemDefManager()->get(name).groups, "drink") == 0)
		throw Refusal{ "not_consumed", name + " isn't something that's eaten or drunk" };
	Things &things = with.things;
	const int had = things.count(name);
	return std::make_unique<Asked>(Asked::Opts{ .ask = [&things, name]() -> std::optional<Refusal> {
			const std::optional<std::string> why = things.wield(things.slotOf(name));
			return why ? std::optional<Refusal>({ "cant_hold", *why }) : std::nullopt;
		}, .holds = [&things, name, had] { return things.count(name) < had; },
		.says = [name] {
			Json::Value v;
			v["outcome"] = "consumed";
			v["item"] = name;
			return v;
		}, .no = "it wasn't taken", .presses = Hands::Pressed{ .place = true } });
}

std::unique_ptr<Skill> take(Args &args, const With &with, const Now &)
{
	const std::optional<Args::At> at = args.at("at", false);
	const std::optional<std::string> what = args.text("what"), item = args.text("item");
	const int count = (int)args.number("count", 1, 65535).value_or(0);
	args.done();
	return std::make_unique<Moving>(Moving::Opts{ .with = with, .opening = openingOf(at, what, with), .from = { List::STORE, List::FIRE_OUT, List::FIRE_IN, List::FUEL },
		.to = List::MAIN, .item = item.value_or(""), .count = count, .outcome = "taken" });
}

std::unique_ptr<Skill> put(Args &args, const With &with, const Now &)
{
	const std::optional<Args::At> at = args.at("at", false);
	const std::optional<std::string> what = args.text("what"), item = args.text("item"), into = args.text("into");
	const int count = (int)args.number("count", 1, 65535).value_or(0);
	args.done();
	if (!item)
		throw Refusal{ "bad_args", "put needs item: a thing it has" };
	List to = List::STORE;
	if (into) {
		if (*into != "store" && *into != "fire_in" && *into != "fuel" && *into != "worn")
			throw Refusal{ "bad_args", "into is store (a chest's), fire_in or fuel (a kiln's or a furnace's), or worn (its own armour)" };
		to = *into == "store" ? List::STORE : *into == "fuel" ? List::FUEL : *into == "worn" ? List::WORN : List::FIRE_IN;
	}
	const std::string name = names::carried(with.things, *with.client.getItemDefManager(), *item);
	return std::make_unique<Moving>(Moving::Opts{ .with = with, .opening = to == List::WORN ? nullptr : openingOf(at, what, with), .from = { List::MAIN }, .to = to, .item = name,
		.count = count, .outcome = to == List::WORN ? "worn" : "put", .leaves = to != List::WORN });
}

} // namespace headless::skills
