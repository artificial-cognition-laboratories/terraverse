// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include "src/shared/platform/network/address.h"
#include <json/json.h>
#include <memory>
#include <optional>
#include <string>

class UDPSocket;

namespace online {

/*
	The way through Terraverse's relay (apps/relay) for two networks that won't
	connect directly. Its door gives each join a port of its own; once both
	sides have said hello there, it passes the game's packets between them
	untouched, so the rest of the engine sees an ordinary address.
*/

// What ArcLabs gives each side of a join: the relay's door, and a signed token.
struct RelayPass
{
	Address door;
	std::string token;
};

// nullopt for null (ArcLabs has no relay); throws BaseException when malformed.
std::optional<RelayPass> relayPassFromJson(const Json::Value &value);

// One side's hellos, from a socket someone else owns and reads.
class RelayHello
{
public:
	struct Opts { RelayPass pass; int handle; };
	enum class State { Asking, Entering, Entered, Full };

	explicit RelayHello(Opts opts);

	// Says hello when it's due: often until the relay has us, then to keep the router's mapping.
	void step(u64 now);
	// Takes a datagram if it's the relay's answer to this token.
	bool hear(const Address &sender, const u8 *data, size_t size);

	State state() const { return m_state; }
	// This join's port on the relay, from Entering on.
	const Address &session() const { return m_session; }

private:
	Opts m_opts;
	State m_state = State::Asking;
	Address m_session;
	u64 m_next = 0; // ms
};

// A joiner's way in: the client must connect from this socket.
struct RelayRoute
{
	std::shared_ptr<UDPSocket> socket;
	Address address;
};

// Enters on a socket of its own. Blocks for at most ~1.5 s; nullopt, and the
// log says why, when the relay is full or doesn't answer.
std::optional<RelayRoute> enterRelay(const RelayPass &pass);

} // namespace online
