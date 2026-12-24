// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/players/furnishing.h"
#include "src/server/runtime/players/beds.h"
#include "src/server/runtime/players/stations.h"

namespace players::furnishing {

bool use(Server &server, PlayerSAO *sao, v3s16 at)
{
	return stations::use(server, sao, at) || beds::use(server, sao, at);
}

bool heard(Server &server, PlayerSAO *sao, const std::string &name)
{
	return stations::heard(server, sao, name);
}

void step(Server &server)
{
	stations::step(server);
	beds::step(server);
}

} // namespace players::furnishing
