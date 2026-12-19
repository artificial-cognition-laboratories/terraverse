// What mods keep: each mod's values by scope ("universe", "world:<body>", "schedules") and key,
// as JSON, saved in <world>/mods/<mod>.json as each is written, so a crash loses nothing kept.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"
#include <json/json.h>
#include <map>
#include <string>

namespace modapi {

class Store {
public:
	struct Opts {
		std::string world;  // the world's folder
	};
	explicit Store(Opts o);

	// store.get [mod, scope, key] → JSON, or nil; store.set [mod, scope, key, JSON or nil]
	sidecar::Entries calls();

private:
	// A mod's file, read the first time it's asked for. Refuses STORE_UNREADABLE.
	Json::Value &of(const std::string &mod);
	void save(const std::string &mod);
	std::string pathOf(const std::string &mod) const;

	std::string m_folder;
	std::map<std::string, Json::Value> m_mods;
};

} // namespace modapi
