#pragma once

#include <optional>
#include <string>

// A server's rules (server.config.ts `rules`, written into .terra/manifest.json by prepare): how
// every world it runs in is played, however that world was started. A rule the server leaves out
// is the world's own (world.mt).
namespace rules {

struct Rules {
	std::optional<bool> damage = std::nullopt;
	std::optional<bool> creative = std::nullopt;
	// the sky held at this hour (0–24), its days not turning; game time, and what's timed by it, still runs
	std::optional<double> hour = std::nullopt;
};

// Read from a prepared server folder; throws if its manifest can't be read.
Rules read(const std::string &server_folder);

}
