// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/platform/base/exceptions.h"
#include "src/server/platform/online/http.h"
#include "src/server/platform/online/relay.h"
#include "src/engine/platform/network/address.h"
#include <memory>
#include <string>

class UDPSocket;

namespace online {

// An expected "no" on the way to a friend's world; the message is for the player.
struct JoinRefused : BaseException
{
	using BaseException::BaseException;
};

// Everything the game needs to connect to a friend's world.
struct JoinPlan
{
	std::shared_ptr<UDPSocket> socket; // the client connects from it: STUN mapped, or the relay's
	Address target;
	std::optional<RelayRoute> relay; // to turn to when target doesn't answer; unset when target is the relay
	std::string ticket;
	std::string world;
	std::string unreachable; // what to say if the connection times out
};

struct JoinOpts
{
	Api api;
	std::string host_id;
	std::string host_name;
	bool relay_only; // skip the direct way, to test the relay
};

/*
	Gets ready to join a friend's world: makes the socket the game will
	connect from, asks STUN what it looks like from outside, and asks ArcLabs
	for a ticket — which also tells the host where to send its punches. Blocks
	for a few seconds; off the main thread. Throws JoinRefused.
*/
JoinPlan prepareJoin(const JoinOpts &opts);

} // namespace online
