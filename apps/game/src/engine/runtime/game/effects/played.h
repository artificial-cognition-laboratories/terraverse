// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/engine/runtime/game/people.h"
#include "src/engine/platform/network/networkprotocol.h"
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace engine { struct World; }

namespace effects_played {

/*
	Effects as the server plays them (sprint 183): the mods' definitions (content.effects), read once when the
	world starts so one that's wrong stops it there, and told to each player near a play (TOCLIENT_EFFECT): a
	definition the first time it's theirs, then each play, move and stop. Clients play them; the server never
	steps a voxel. Positions in nodes.

	The server thread.
*/
class Played
{
public:
	// An effect a mod declared: its name and definition as JSON.
	struct Def
	{
		std::string name, json;
	};
	struct Opts
	{
		engine::World &world;
		std::vector<Def> defs;
	};
	// Throws BaseException naming the effect and what's wrong in it.
	static std::unique_ptr<Played> boot(Opts o);

	bool has(const std::string &name) const { return m_defs.count(name) != 0; }
	struct Play
	{
		std::string name;
		v3f at{ 0, 0, 0 };   // nodes; held, its offset in the object's axes (x right, y up, z ahead)
		v3f dir{ 0, 1, 0 };
		v3f velocity{ 0, 0, 0 }; // m/s: the clients carry it on
		uint16_t object = 0;     // held by it, going where it goes (0: none)
		float length = 0;        // a line's or bolt's, m (0: its own)
		uint64_t seed = 0;       // 0: the next of the server's
	};
	// One played; its id, for moving or stopping it (0 for one that's never moved: one burst where it was).
	uint32_t play(Play p);
	void move(uint32_t id, v3f at, v3f dir, v3f velocity);
	void stop(uint32_t id);
	// A player joined: they've been told nothing yet (whoever had their peer id before them had).
	void joined(session_t peer);

	static constexpr float SEEN = 160; // nodes: told to players this near

private:
	explicit Played(Opts o) : o(std::move(o)) {}
	void tell(session_t peer, uint32_t id, const Play &p);

	Opts o;
	std::map<std::string, std::string> m_defs;   // json by name
	std::map<session_t, std::set<std::string>> m_told; // which each peer has
	std::map<uint32_t, v3f> m_where;             // each still played, where it was last
	std::map<uint32_t, Play> m_held;              // each held by an object, told to whoever joins
	uint32_t m_next = 1;
	uint64_t m_seed = 0x9e3779b97f4a7c15ull;
};

} // namespace effects_played
