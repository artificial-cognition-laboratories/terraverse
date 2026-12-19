// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/build/define/content/subgames.h"
#include <json/json.h>
#include <optional>
#include <string>
#include <vector>

namespace terragen { struct WorldCode; }

namespace shell {

// A world code from the page; a bad one is refused with a message for the player.
terragen::WorldCode readWorldCode(const std::string &code);

// The saved worlds of one game: list, create, delete. Worlds of other games
// in the same user directory are not ours and are never shown or touched.
class Worlds
{
public:
	explicit Worlds(const std::string &gameid) : m_gameid(gameid) {}

	std::vector<WorldSpec> list() const;
	// `code` is the world code (TF1.…): terragen builds the land from it.
	// `settings` go into the world's world.mt (see validateSetting in
	// worlds.cpp). Fails (shell/errors.json).
	WorldSpec create(const std::string &name, const std::string &code,
			const Json::Value &settings) const;
	void remove(const std::string &path) const;      // fails (shell/errors.json)
	void pin(const std::string &path, bool pinned) const;
	void rename(const std::string &path, const std::string &name) const; // refused for no name
	WorldSpec find(const std::string &path) const;   // fails (shell/errors.json)
	// Before playing a world: its creative_mode / enable_damage (world.mt)
	// become the engine's, as the old Lua menu did when you picked a world.
	void select(const WorldSpec &world) const;
	// When a world was last opened (seconds since the epoch: select()), if
	// ever. Throws for a value that isn't one.
	std::optional<int64_t> lastOpened(const WorldSpec &world) const;
	// The world code of the world opened last, if any was (the menu shows
	// its system), of those this build can still make (an older build's code
	// is passed over).
	std::optional<std::string> lastVisited() const;

private:
	std::string m_gameid;
};

} // namespace shell
