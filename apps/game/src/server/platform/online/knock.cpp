// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/platform/online/knock.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/server/platform/online/http.h"

namespace online {

std::vector<Knock> knocksFrom(const std::string &data)
{
	// Named, never looped over as parse(data)["knocks"]: C++17 destroys that
	// temporary before the loop's body, and the host heard no joiner at all.
	const Json::Value answer = parse(data);
	if (!answer.isObject() || !answer["knocks"].isArray())
		throw BaseException("online: ArcLabs answered a waiting host without knocks");
	std::vector<Knock> out;
	for (const Json::Value &knock : answer["knocks"]) {
		if (!knock.isObject() || !knock["username"].isString())
			throw BaseException("online: a knock needs a username");
		out.push_back({ knock["username"].asString(), endpointFromJson(knock["endpoint"]),
				relayPassFromJson(knock["relay"]) });
	}
	return out;
}

} // namespace online
