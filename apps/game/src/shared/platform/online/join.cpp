// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/shared/platform/online/join.h"
#include "src/shared/platform/online/endpoint.h"
#include "src/shared/platform/system/log.h"
#include "src/shared/platform/network/socket.h"
#include "src/shared/platform/online/stun.h"

namespace online {

JoinPlan prepareJoin(const JoinOpts &opts)
{
	auto socket = std::make_shared<UDPSocket>(UDPSocket::CreateEphemeral(false));
	Mapping mapping = probe(*socket);
	Endpoint me;
	me.pub = mapping.pub;
	me.lan = lanAddresses(socket->GetLocalAddress().getPort());
	me.nat = !mapping.pub ? "unknown" : mapping.symmetric ? "symmetric" : "cone";

	Json::Value body;
	body["host"] = opts.host_id;
	body["endpoint"] = toJson(me);
	HTTPFetchResult result = fetch(request(opts.api, HTTP_POST, "/api/terrafirma/join", body));
	if (!result.succeeded)
		throw JoinRefused("Couldn't reach ArcLabs. Check your connection.");
	if (result.response_code >= 500)
		throw BaseException("online: join failed (" + std::to_string(result.response_code) + "): " + result.data);
	if (result.response_code != 200)
		throw JoinRefused(reason(result.response_code, result.data));

	Json::Value answer = parse(result.data);
	if (!answer["ticket"].isString() || !answer["world"].isString())
		throw BaseException("online: join answered without a ticket or world");
	Endpoint host = endpointFromJson(answer["host"]);

	// Entered now, so it's there the moment the direct way turns out not to be.
	std::optional<RelayPass> pass = relayPassFromJson(answer["relay"]);
	std::optional<RelayRoute> relay = pass ? enterRelay(*pass) : std::nullopt;

	std::optional<Address> target = route(me, host);
	// Both change ports for every connection: neither can be told where to send.
	if (opts.relay_only || (host.nat == "symmetric" && me.nat == "symmetric"))
		target.reset();
	const std::string networks = " (they're " + host.nat + ", we're " + me.nat + ")";
	const std::string ticket = answer["ticket"].asString(), world = answer["world"].asString();
	const std::string why = unreachable(opts.host_name, me, host) +
			(relay ? " The relay didn't get through either." : " The relay couldn't be used either.");

	if (target) {
		actionstream << "online: joining " << opts.host_name << " directly at " << str(*target) << networks
				<< (relay ? "; the relay is ready" : "; no relay") << std::endl;
		return { socket, *target, relay, ticket, world, why };
	}
	if (!relay)
		throw JoinRefused(why);
	actionstream << "online: joining " << opts.host_name << " through the relay at " << str(relay->address)
			<< networks << std::endl;
	return { relay->socket, relay->address, std::nullopt, ticket, world, why };
}

} // namespace online
