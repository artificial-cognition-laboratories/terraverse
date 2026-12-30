// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/names.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/util/text/string.h"
#include <algorithm>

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

bool has(const std::string &text, const std::vector<std::string> &words)
{
	return !words.empty() && std::all_of(words.begin(), words.end(), [&](const std::string &w) { return text.find(w) != std::string::npos; });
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

std::vector<u16> blocks(const NodeDefManager &ndef, const std::string &said)
{
	content_t exact;
	if (ndef.getId(said, exact))
		return { exact };
	std::vector<u16> out;
	if (said.starts_with("tag:")) {
		const std::string tag = said.substr(4);
		each(ndef, [&](u16 id, const ContentFeatures &d) {
			if (itemgroup_get(d.groups, tag) > 0)
				out.push_back(id);
		});
		return out;
	}
	const std::vector<std::string> words = wordsOf(said);
	each(ndef, [&](u16 id, const ContentFeatures &d) {
		if (has(plain(d.name), words))
			out.push_back(id);
	});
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

} // namespace headless::skills::names
