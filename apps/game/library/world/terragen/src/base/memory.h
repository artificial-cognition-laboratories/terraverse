// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstdint>
#include <functional>

/*
	What terragen holds in memory, said as it changes (AGENTS.md: a system that holds memory says so; the engine shows
	it in the debugger's Memory tab). terragen has no engine below it, so it tells whoever's set a report, as making a
	world does (progress.h). Every world of the process together; nothing's said with none set.
*/
namespace terragen::memory {

enum class Owner : uint8_t { RiverRegions, RiverLattice, Count };
constexpr const char *NAMES[(int)Owner::Count] = { "Terrain: river regions", "Terrain: river lattice" };

// what's held now of `owner`, in bytes and pieces: told on each change, from any thread
void setReport(std::function<void(const char *name, uint64_t bytes, uint64_t count)> report);

// (the owners': `bytes` taken or let go, and a piece with them; any thread)
void held(Owner owner, int64_t bytes, int64_t count);

} // namespace terragen::memory
