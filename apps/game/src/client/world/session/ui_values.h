// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

class Client;

/*
	What the server's told this player's page (Server::setUi), by key, as it last was: what guns there are, the station
	they have open, the weather. A page shows them (shell::Ui sends them on), and what the hands do reads them (arms::Firing,
	cut::Chopping), so a body with no page keeps them too (sprint 210). The client's main thread.
*/
class UiValues
{
public:
	// What's arrived since it was last asked, kept: each key and its value (null: unset). Throws for one that isn't JSON:
	// the server wrote it, so that's a bug.
	std::vector<std::pair<std::string, Json::Value>> take(Client &client);
	bool has(const std::string &key) const { return m_values.count(key) != 0; }
	// The latest value for a key, or null when unset.
	const Json::Value &get(const std::string &key) const;
	const std::unordered_map<std::string, Json::Value> &all() const { return m_values; }

private:
	std::unordered_map<std::string, Json::Value> m_values;
};
