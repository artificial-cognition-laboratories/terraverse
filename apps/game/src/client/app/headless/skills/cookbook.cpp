// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/cookbook.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/ui_values.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include <algorithm>

namespace headless::skills {

namespace {

constexpr int GRID = 3, CARRIED = 2; // the craft list's width, and how much of it there is without a bench

// "name count", a count of one unsaid.
Cookbook::Made madeOf(const std::string &said)
{
	const size_t space = said.find(' ');
	return { .item = said.substr(0, space), .count = space == std::string::npos ? 1 : std::max(1, std::atoi(said.c_str() + space + 1)) };
}

} // namespace

std::string saidOf(const std::string &asked) { return asked.rfind("group:", 0) == 0 ? "tag:" + asked.substr(6) : asked; }

bool Cookbook::Recipe::bench() const
{
	return width == 0 ? takes.size() > CARRIED * CARRIED : width > CARRIED || takes.size() > size_t(width * CARRIED);
}

int Cookbook::Recipe::slot(size_t i) const
{
	const int across = width > 0 ? width : bench() ? GRID : CARRIED;
	return (int)i / across * GRID + (int)i % across;
}

const Cookbook::Book *Cookbook::open()
{
	if (m_book)
		return &*m_book;
	if (!m_told.has("recipes")) {
		if (!m_asked)
			m_client.sendUiEvent("recipes.ask", "{}");
		m_asked = true;
		return nullptr;
	}
	const Json::Value &told = m_told.get("recipes");
	Book book;
	for (const Json::Value &r : told["grid"]) {
		Recipe one{ .makes = madeOf(r["makes"].asString()), .width = r["width"].asInt() };
		for (const Json::Value &t : r["takes"])
			one.takes.push_back(t.asString());
		for (const Json::Value &t : r["tools"])
			one.tools.push_back(t.asString());
		book.grid.push_back(std::move(one));
	}
	for (const Json::Value &f : told["fires"])
		book.fires.push_back({ .in = f["in"].asString(), .takes = f["takes"].asString(), .makes = madeOf(f["makes"].asString()), .seconds = f["seconds"].asFloat() });
	for (const Json::Value &f : told["fuels"])
		book.fuels.push_back({ .is = f["is"].asString(), .seconds = f["seconds"].asFloat() });
	m_book = std::move(book);
	return &*m_book;
}

bool Cookbook::is(const std::string &item, const std::string &asked) const
{
	if (asked.rfind("group:", 0) != 0)
		return item == asked;
	return itemgroup_get(m_client.getItemDefManager()->get(item).groups, asked.substr(6)) > 0;
}

std::map<std::string, int> Cookbook::has(const Things &things)
{
	std::map<std::string, int> out;
	for (const Things::List which : { Things::List::MAIN, Things::List::CRAFT })
		if (const InventoryList *list = things.list(which))
			for (u32 i = 0; i < list->getSize(); i++)
				if (const ItemStack &s = list->getItem(i); !s.empty())
					out[s.name] += s.count;
	return out;
}

Cookbook::Filled Cookbook::fill(const Recipe &recipe, const std::map<std::string, int> &has, int times) const
{
	std::map<std::string, int> left = has;
	Filled out{ .slots = std::vector<std::string>(recipe.takes.size()), .missing = {} };
	const auto kept = [&](const std::string &asked) { return std::find(recipe.tools.begin(), recipe.tools.end(), asked) != recipe.tools.end(); };
	// what's asked for by name first, so a tag doesn't take the one thing a name needs
	for (const bool tagged : { false, true })
		for (size_t i = 0; i < recipe.takes.size(); i++) {
			const std::string &asked = recipe.takes[i];
			if (asked.empty() || (asked.rfind("group:", 0) == 0) != tagged)
				continue;
			const int needs = kept(asked) ? 1 : times;
			std::pair<std::string, int> best{ "", 0 };
			for (const auto &[item, count] : left)
				if (count > best.second && is(item, asked))
					best = { item, count };
			if (best.second >= needs) {
				out.slots[i] = best.first;
				left[best.first] -= needs;
			} else {
				out.missing[asked] += needs - best.second;
				left[best.first] = 0;
			}
		}
	return out;
}

} // namespace headless::skills
