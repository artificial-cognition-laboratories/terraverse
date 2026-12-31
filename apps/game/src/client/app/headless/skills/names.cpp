// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/names.h"
#include "src/client/app/headless/hands/things.h"
#include "src/client/app/headless/skills/skill.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/util/text/string.h"
#include <algorithm>
#include <functional>
#include <set>

namespace headless::skills::names {

namespace {

std::string plain(const std::string &s)
{
	std::string out = lowercase(s);
	std::replace_if(out.begin(), out.end(), [](char c) { return c == '_' || c == ':' || c == '-'; }, ' ');
	return out;
}

std::vector<std::string> wordsOf(const std::string &said)
{
	std::vector<std::string> out;
	for (const std::string &w : str_split(plain(said), ' '))
		if (!w.empty())
			out.push_back(w);
	return out;
}

// A word as names have it: "wooden" is of wood, and "logs" are log.
std::string stem(const std::string &w)
{
	for (const char *end : { "en", "s" })
		if (const std::string_view tail = end; w.size() > tail.size() + 2 && w.ends_with(tail))
			return w.substr(0, w.size() - tail.size());
	return w;
}

bool has(const std::string &text, const std::vector<std::string> &words)
{
	return !words.empty() && std::all_of(words.begin(), words.end(), [&](const std::string &w) { return text.find(stem(w)) != std::string::npos; });
}

// Every block there is to meet: not air, nor what's nothing.
template <class F> void each(const NodeDefManager &ndef, F f)
{
	for (u32 id = 0; id < ndef.size(); id++)
		if (id != CONTENT_AIR && id != CONTENT_IGNORE && id != CONTENT_UNKNOWN)
			if (const ContentFeatures &d = ndef.get((content_t)id); !d.name.empty())
				f((u16)id, d);
}

} // namespace

std::string gives(const ContentFeatures &d)
{
	return d.drop ? d.drop->substr(0, d.drop->find(' ')) : d.name;
}

std::vector<u16> blocks(const NodeDefManager &ndef, const std::string &said)
{
	std::vector<u16> out;
	const auto take = [&](const std::function<bool(const ContentFeatures &)> &is) {
		each(ndef, [&](u16 id, const ContentFeatures &d) {
			content_t dug;
			const bool other = d.drop && !d.drop->empty();
			if (is(d) || (other && ndef.getId(gives(d), dug) && is(ndef.get(dug))))
				out.push_back(id);
		});
	};
	const auto tagged = [](const std::string &tag) { return [tag](const ContentFeatures &d) { return itemgroup_get(d.groups, tag) > 0; }; };
	content_t exact;
	if (ndef.getId(said, exact))
		take([&](const ContentFeatures &d) { return d.name == ndef.get(exact).name; });
	else if (said.starts_with("tag:"))
		take(tagged(said.substr(4)));
	else {
		const std::vector<std::string> words = wordsOf(said);
		take([&](const ContentFeatures &d) { return has(plain(d.name), words); });
		if (out.empty() && words.size() == 1) // ("tree": no block's called it, and a trunk is one)
			take(tagged(words.front()));
	}
	return out;
}

std::vector<std::string> like(const NodeDefManager &ndef, const std::string &said, size_t count)
{
	// by the three-letter runs they share: "cobblestone" is near "cobble", "oaklog" near "oak_log"
	std::string joined;
	for (const std::string &w : wordsOf(said))
		joined += w;
	std::vector<std::pair<int, std::string>> by;
	each(ndef, [&](u16, const ContentFeatures &d) {
		std::string name = plain(d.name.substr(d.name.find(':') + 1));
		name.erase(std::remove(name.begin(), name.end(), ' '), name.end());
		int shared = 0;
		for (size_t i = 0; i + 3 <= joined.size(); i++)
			shared += name.find(joined.substr(i, 3)) != std::string::npos ? 1 : 0;
		if (shared > 0)
			by.emplace_back(shared * 100 - (int)name.size(), d.name);
	});
	std::sort(by.begin(), by.end(), [](const auto &a, const auto &b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
	std::vector<std::string> out;
	for (size_t i = 0; i < by.size() && i < count; i++)
		out.push_back(by[i].second);
	return out;
}

bool matches(const std::string &name, const std::string &said) { return has(plain(name), wordsOf(said)); }

std::string carried(const Things &things, const IItemDefManager &idef, const std::string &said)
{
	std::set<std::string> has;
	for (const Things::List which : { Things::List::MAIN, Things::List::CRAFT, Things::List::WORN })
		if (const InventoryList *list = things.list(which))
			for (u32 i = 0; i < list->getSize(); i++)
				if (!list->getItem(i).empty())
					has.insert(list->getItem(i).name);
	std::string best;
	for (const std::string &name : has) {
		if (name == said)
			return name;
		const bool is = said.starts_with("tag:") ? itemgroup_get(idef.get(name).groups, said.substr(4)) > 0 : matches(name, said);
		if (is && (best.empty() || name.size() < best.size()))
			best = name;
	}
	if (!best.empty())
		return best;
	Refusal no{ "has_none", "it has no " + said };
	no.more["has"] = Json::Value(Json::arrayValue);
	for (const std::string &name : has)
		no.more["has"].append(name);
	throw no;
}

} // namespace headless::skills::names
