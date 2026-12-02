// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/shared/platform/online/http.h"
#include "src/shared/platform/online/relay.h"
#include <memory>
#include <string>

class UDPSocket;

namespace online {

/*
	How a game goes online, decided by the menu and carried to the game in
	GameStartData. The ticket itself rides in GameClientData::password: the
	host's own secret, or the one ArcLabs gave a joiner.
*/
struct Launch
{
	enum class Kind { Offline, Host, Join } kind = Kind::Offline;
	Api api;
	// Join: the socket the client must connect from, and the relay to turn to (join.h).
	std::shared_ptr<UDPSocket> socket;
	std::optional<RelayRoute> relay;
	// Join: what to say if the connection times out (endpoint.h).
	std::string unreachable;
	// Host: the home's running/, where the world is listed for this machine (listed.h).
	std::string running;
};

} // namespace online
