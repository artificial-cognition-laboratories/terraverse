// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <string>
#include <unordered_map>
#include <optional>
#include <vector>

class Client;

namespace shell {

/*
	What the page needs to show an item: its label and its pictures, which its server drew when
	it was prepared (client/render/bake, sprint 198) and sent with its media; the client keeps
	them (views::ItemPictures) and the page loads them as shell://item/<file>. Nothing's drawn here.
*/
class Items
{
public:
	struct Opts {
		Client *client;
	};

	explicit Items(const Opts &opts) : m_opts(opts) {}

	// Whether the items and their pictures have all arrived: till then, nothing's described.
	bool ready() const;
	const Json::Value &describe(const std::string &name);
	// All visible registered items.
	Json::Value catalog();

private:
	// The items the creative inventory lists, in order (computed once: the definitions are fixed in a session)
	const std::vector<std::string> &listed();

	Opts m_opts;
	std::unordered_map<std::string, Json::Value> m_described;
	std::optional<std::vector<std::string>> m_listed;
};

} // namespace shell
