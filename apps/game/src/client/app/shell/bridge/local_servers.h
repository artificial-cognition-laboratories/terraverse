// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/platform/online/local.h"
#include "src/server/platform/online/ref.h"
#include <json/json.h>
#include <optional>
#include <string>

namespace shell {

/*
	The servers terra runs on this machine: a record each in the home's running/
	(apps/cli: src/terra/running), named by port. The page sees what they are, never
	their secrets; joining one hands the secret to the game's connection alone.
*/
class LocalServers
{
public:
	struct Opts {
		std::string dir; // the home's running/
	};

	explicit LocalServers(Opts opts) : m_opts(std::move(opts)) {}

	// Those running now, as the page shows them (bridge LocalServer[]).
	Json::Value list() const;
	// How to join the one a ref names. Fails (shell/errors.json) when it names no server's address.
	online::LocalJoin join(const std::string &ref) const;
	// How to join the one at `address`. Fails (shell/errors.json) when nothing of terra's runs there.
	online::LocalJoin join(const online::ref::Address &address) const;
	// How to join the one running the world at `path`, or none when nothing does: one engine opens
	// a world at a time (server/build/worlds/world_lock.h), so a world that's up is joined, not opened.
	std::optional<online::LocalJoin> open(const std::string &path) const;

private:
	Opts m_opts;
};

} // namespace shell
