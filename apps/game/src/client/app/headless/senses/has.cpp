// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What a body has: in its hand and in every slot, as numbers; and what it's gained and lost, in words.
#include "src/client/app/headless/senses/sense.h"
#include "src/client/app/headless/hands/hands.h"
#include "src/client/app/headless/hands/things.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include <map>
#include <set>

namespace headless::senses {

namespace {

using List = Things::List;

constexpr float WORN_OUT = 65535; // a tool's wear when it breaks
// Of those lists, how many slots each has said (a numeric sense's of a fixed size).
constexpr struct { List list; int slots; } SAID[] = { { List::MAIN, 36 }, { List::CRAFT, 9 }, { List::MADE, 1 } };

// Every item there is, by its name's place in order, from 1: a number for each that's the same in every run of a world.
class Numbers
{
public:
	float of(Client &client, const std::string &item)
	{
		if (m_by.empty()) {
			std::set<std::string> all;
			client.getItemDefManager()->getAll(all);
			for (const std::string &name : all)
				m_by.emplace(name, (int)m_by.size() + 1);
		}
		const auto it = m_by.find(item);
		return item.empty() || it == m_by.end() ? 0.f : (float)it->second;
	}

private:
	std::map<std::string, int> m_by;
};

class Held : public Sense
{
public:
	std::vector<Json::Value> read(const Moment &now) override
	{
		ItemStack selected, hand;
		const ItemStack &tool = now.player.getWieldedItem(&selected, &hand);
		return { vector({ (float)now.things.held(), m_numbers.of(now.client, selected.name), (float)selected.count, selected.wear / WORN_OUT, now.hands.reach(),
			tool.getToolCapabilities(now.client.idef(), &hand).full_punch_interval, now.hands.digging().value_or(0) }) };
	}

private:
	Numbers m_numbers;
};

class Slots : public Sense
{
public:
	std::vector<Json::Value> read(const Moment &now) override
	{
		Json::Value r;
		for (const auto &[which, slots] : SAID) {
			const InventoryList *list = now.things.list(which);
			for (int i = 0; i < slots; i++) {
				const ItemStack stack = list && (u32)i < list->getSize() ? list->getItem(i) : ItemStack();
				r["v"].append(m_numbers.of(now.client, stack.name));
				r["v"].append(stack.count);
			}
		}
		return { r };
	}

private:
	Numbers m_numbers;
};

/*
	Gained, lost and broken, as they change: all it has, whichever slot it's in, so moving a thing about is neither. A
	change is told once it's stood for a moment: a craft takes a step or two to come through the slots.
*/
class Changes : public Sense
{
public:
	void step(const Moment &now) override { m_steady += now.dtime; }
	std::vector<Json::Value> read(const Moment &now) override
	{
		if (!now.things.list(List::MAIN))
			return {};
		std::map<std::string, int> has;
		std::map<std::string, float> wear;
		for (const List which : { List::MAIN, List::CRAFT, List::WORN })
			if (const InventoryList *list = now.things.list(which))
				for (u32 i = 0; i < list->getSize(); i++)
					if (const ItemStack &s = list->getItem(i); !s.empty()) {
						has[s.name] += s.count;
						wear[s.name] = std::max(wear[s.name], s.wear / WORN_OUT);
					}
		if (has != m_now) {
			m_now = has;
			m_steady = 0;
		}
		if (!m_told) {
			m_told = has; // (what it came with isn't gained)
			m_wear = wear;
			return {};
		}
		if (m_steady < STEADY || has == *m_told)
			return {};
		Json::Value r;
		Json::Value &v = r["text"];
		const auto tell = [&v](const char *how, const std::string &item, int count) {
			Json::Value one;
			one["item"] = item;
			one["count"] = count;
			v[how].append(one);
		};
		std::set<std::string> names;
		for (const auto *some : { &has, &*m_told })
			for (const auto &[name, count] : *some)
				names.insert(name);
		for (const std::string &name : names) {
			const int change = (has.count(name) ? has[name] : 0) - (m_told->count(name) ? m_told->at(name) : 0);
			if (change > 0)
				tell("gained", name, change);
			else if (change < 0)
				tell(m_wear[name] > NEARLY ? "broke" : "lost", name, -change);
		}
		m_told = has;
		m_wear = wear;
		return { r };
	}

private:
	static constexpr float STEADY = 0.2f; // s
	static constexpr float NEARLY = 0.9f; // of its life: one gone as worn as this broke
	std::map<std::string, int> m_now;
	std::optional<std::map<std::string, int>> m_told;
	std::map<std::string, float> m_wear;
	float m_steady = 0;
};

} // namespace

std::vector<std::string> slotsSaid()
{
	std::vector<std::string> out;
	for (const auto &[which, slots] : SAID)
		for (int i = 0; i < slots; i++)
			for (const char *what : { ".item", ".count" })
				out.push_back(std::string(Things::nameOf(which)) + "." + std::to_string(i) + what);
	return out;
}

std::unique_ptr<Sense> held() { return std::make_unique<Held>(); }
std::unique_ptr<Sense> slots() { return std::make_unique<Slots>(); }
std::unique_ptr<Sense> changes() { return std::make_unique<Changes>(); }

} // namespace headless::senses
