// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/hands/things.h"
#include <json/json.h>
#include <map>
#include <optional>
#include "src/client/app/headless/skills/names.h"
#include <algorithm>
#include <string>
#include <vector>

class Client;
class UiValues;

namespace headless::skills {

/*
	How things are made in this world (sprint 210), as the server has them (mods/recipes.h, `cookbook`): asked for once, the
	first time a skill wants them, and read from there on.
*/
class Cookbook
{
public:
	Cookbook(Client &client, const UiValues &told) : m_client(client), m_told(told) {}

	struct Made
	{
		std::string item;
		int count = 1;
	};
	struct Recipe
	{
		Made makes;
		int width = 0;                    // of its pattern; 0: in any order
		std::vector<std::string> takes;   // row by row, "" an empty slot; a thing or "group:x"
		std::vector<std::string> tools;   // of those, what's kept
		bool bench() const;               // it doesn't fit in the two by two it carries
		int slot(size_t i) const;         // where in the grid's three by three takes[i] goes
	};
	struct Fire
	{
		std::string in; // kiln or furnace
		std::string takes;
		Made makes;
		float seconds;
	};
	struct Fuel
	{
		std::string is;
		float seconds;
	};
	struct Book
	{
		std::vector<Recipe> grid;
		std::vector<Fire> fires;
		std::vector<Fuel> fuels;
	};
	// None: it's been asked for, and hasn't come.
	const Book *open();

	// What each slot of a recipe would be, `times` over, out of what it has; and what it's short of.
	struct Filled
	{
		std::vector<std::string> slots;
		std::map<std::string, int> missing; // none: it can be made
	};
	Filled fill(const Recipe &recipe, const std::map<std::string, int> &has, int times) const;
	// Whether a thing is what a recipe asks for.
	bool is(const std::string &item, const std::string &asked) const;
	static std::map<std::string, int> has(const Things &things);
	// Those that make what's meant, the ones whose name is just that before those that only have its words, the shortest first.
	template <class R> static std::vector<const R *> making(const std::vector<R> &all, const std::string &said)
	{
		std::vector<const R *> out;
		for (const R &r : all)
			if (r.makes.item == said)
				out.push_back(&r);
		if (!out.empty())
			return out;
		for (const R &r : all)
			if (names::matches(r.makes.item, said))
				out.push_back(&r);
		std::stable_sort(out.begin(), out.end(), [](const R *a, const R *b) { return a->makes.item.size() < b->makes.item.size(); });
		return out;
	}

private:
	Client &m_client;
	const UiValues &m_told;
	std::optional<Book> m_book;
	bool m_asked = false;
};

// "group:x" as a mind says it: "tag:x".
std::string saidOf(const std::string &asked);

} // namespace headless::skills
