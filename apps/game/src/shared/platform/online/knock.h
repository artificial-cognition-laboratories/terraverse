// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/shared/platform/online/endpoint.h"
#include "src/shared/platform/online/relay.h"
#include <optional>
#include <string>
#include <vector>

namespace online {

// A joiner on the way, as ArcLabs tells the host (arclabs: platform/terrafirma/social.ts Knock).
struct Knock
{
	std::string username;
	Endpoint endpoint;
	std::optional<RelayPass> relay;
};

// What ArcLabs answered a host waiting on joiners; throws BaseException when malformed.
std::vector<Knock> knocksFrom(const std::string &data);

} // namespace online
