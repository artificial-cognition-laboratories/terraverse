// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/engine/runtime/state/map/reach.h"
#include "src/engine/platform/network/networkprotocol.h" // session_t
#include <functional>
#include <unordered_set>
#include <vector>

class EmergeManager;
class Map;
class NaturalSends;

/*
	What a player's sent first (sprint 145): the blocks along their way, soonest first, before
	the shells round them (RemoteClient::GetNextBlocks). What isn't made yet is asked of emerge;
	to a client that makes land, what's never been made goes at once, for it to make (NaturalSends),
	and the server makes it after.
*/
class Ahead
{
public:
	struct Opts
	{
		Reach::Opts reach;
	};
	explicit Ahead(Opts o);

	struct Ask
	{
		Map &map;
		EmergeManager &emerge;
		NaturalSends &natural;
		session_t peer;
		v3f at, velocity;                      // nodes, nodes a second
		size_t room;                           // how many more may be sent now
		std::function<bool(v3s16)> sent;       // sent already, or being sent: not again
	};
	struct Picked
	{
		std::vector<Reach::Block> send;        // soonest first
		std::unordered_set<v3s16> blocks;      // the same, for the shells to pass over
	};
	Picked pick(const Ask &ask) const;

private:
	const Reach m_reach;
};
