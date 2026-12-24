// "Hold F: Open the door · 750" (sprint 185): a mod's prompt on an area of blocks. Each step the game finds,
// for each player, the prompt they look at within reach, and shows it ("prompt"). F starts a hold; kept
// looking at it for its `hold` seconds, the mod hears it used, once. Looking away lets go.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"
#include "src/server/runtime/mods/sidecar/outbox.h"
#include "library/platform/base/irrlichttypes_bloated.h"
#include <map>
#include <optional>
#include <string>

class Server;
class PlayerSAO;

namespace modapi {

class Blocks;

class Prompts {
public:
	struct Opts {
		Server &server;
		sidecar::Outbox &outbox;
		const Blocks &blocks;
	};
	explicit Prompts(Opts o);

	sidecar::Entries calls();

	// Each server step: what each player looks at, and their holds.
	void step(float dt);
	// F pressed, with nothing else to do: a hold starts on the prompt they look at.
	// → whether they were looking at one.
	bool pressed(PlayerSAO &who);
	// The sidecar started again: its prompts went with it.
	void reset();

private:
	struct Prompt {
		aabb3f box{ v3f(), v3f() }; // BS
		std::string text;
		std::string cost;    // shown beside it ("750"); what it costs is the mod's to take
		float hold = 0;      // s
	};
	struct Looking {
		std::optional<s64> at; // the prompt shown
		float held = -1;       // s into a hold (-1: none)
		float sent = -2;       // the progress last sent, in tenths
	};
	// The prompt a player looks at within reach, nearest first.
	std::optional<s64> lookedAt(PlayerSAO &who) const;
	void show(PlayerSAO &who, Looking &l);

	Server &m_server;
	sidecar::Outbox &m_outbox;
	const Blocks &m_blocks;
	std::map<s64, Prompt> m_prompts;           // by id (the mod's handle)
	std::map<std::string, Looking> m_looking;  // by player
};

} // namespace modapi
