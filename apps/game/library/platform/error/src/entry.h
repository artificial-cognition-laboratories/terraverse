// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstdint>
#include <string_view>

namespace err {

// Who a failure belongs to: what a person reading it should look at
enum class Source : uint8_t { Player, World, Mod, Engine, Network, File };
// How far it got: the operation didn't finish, a fallback carried it, or it goes on lesser
enum class Severity : uint8_t { Fatal, Recovered, Degraded };

inline constexpr std::string_view SOURCE_NAMES[] = { "player", "world", "mod", "engine", "network", "file" };
inline constexpr std::string_view SEVERITY_NAMES[] = { "fatal", "recovered", "degraded" };

constexpr std::string_view name(Source s) { return SOURCE_NAMES[static_cast<uint8_t>(s)]; }
constexpr std::string_view name(Severity s) { return SEVERITY_NAMES[static_cast<uint8_t>(s)]; }

// One failure the game can name: a catalogue's entry (an errors.json, made into its errors.gen.h by
// `bun gen:errors`). Never written by hand, so a call site can only name one that's catalogued.
struct Entry
{
	std::string_view key;         // BAD_VERSION, as the catalogue spells it
	std::string_view code;        // TERRA-TERRAGEN-001: stable, never reused
	std::string_view title;       // the headline a person reads
	std::string_view description; // a sentence or two for someone who's never read the code
	Source source;
	Severity severity;
	// The person caused it and can fix it: shown as its headline, never with our internals
	bool expected;
};

} // namespace err
