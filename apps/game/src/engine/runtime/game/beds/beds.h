// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <optional>
#include <map>
#include <string>

class PlayerSAO;
namespace engine { struct World; }

/*
	Beds (sprint 201): a block in the group `bed` (a mod's `bed: true`). Lain in (F), it's where its sleeper wakes
	after dying, kept with them (their meta's `bed`), till it's gone; and at night they sleep. When everyone here is
	asleep the night's skipped (server/runtime/players/beds). Server thread only.
*/
namespace beds {

class Beds
{
public:
	static constexpr f32 STAYS = 1.5f; // nodes: further from their bed than this, they've got up

	// `player` lay in the bed at `at` (its first block): their bed from now on; asleep if it's `night`. Whether it was one.
	[[nodiscard]] bool use(engine::World &world, PlayerSAO *player, v3s16 at, bool night);
	// Who's got up, or gone: awake. Whether everyone here is asleep now, and there's someone.
	[[nodiscard]] bool step(engine::World &world);
	// Morning: everyone awake.
	void wake() { m_asleep.clear(); }
	bool asleep(const std::string &player) const { return m_asleep.count(player) != 0; }

	// Where `player` wakes after dying: beside their bed, if it's still there (BS units).
	static std::optional<v3f> respawn(engine::World &world, PlayerSAO *player);

private:
	std::map<std::string, v3s16> m_asleep; // each sleeper's bed
};

} // namespace beds
