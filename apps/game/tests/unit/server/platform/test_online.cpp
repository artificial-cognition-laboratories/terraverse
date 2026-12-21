// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/server/platform/online/endpoint.h"
#include "src/server/platform/online/gate.h"
#include "src/server/platform/online/knock.h"
#include "src/server/platform/online/relay.h"
#include "src/server/platform/online/stun.h"
#include "src/engine/platform/network/socket.h"

using namespace online;

namespace {

TxId tx(const char *hex);
std::string bytes(const char *hex);

} // namespace

TEST_CASE("Online: a STUN binding request is the bytes the server expects")
{
	TxId id = tx("3a2c963801a17fa6b563cf4b");
	CHECK(bindingRequest(id) == bytes("000100002112a4423a2c963801a17fa6b563cf4b"));
}

// stun.l.google.com's answer to that request, captured: XOR-MAPPED-ADDRESS
// 94.4.137.143:39724.
TEST_CASE("Online: a real STUN answer gives the public address")
{
	TxId id = tx("3a2c963801a17fa6b563cf4b");
	std::string answer = bytes("0101000c2112a4423a2c963801a17fa6b563cf4b002000080001ba3e7f162dcd");
	auto seen = mappedAddress((const u8 *)answer.data(), answer.size(), id);
	CHECK(seen.has_value());
	CHECK(str(*seen) == "94.4.137.143:39724");
}

TEST_CASE("Online: an answer that isn't ours is refused")
{
	std::string answer = bytes("0101000c2112a4423a2c963801a17fa6b563cf4b002000080001ba3e7f162dcd");
	// another transaction's answer
	CHECK(!mappedAddress((const u8 *)answer.data(), answer.size(), tx("000000000000000000000000")));
	// cut short
	CHECK(!mappedAddress((const u8 *)answer.data(), 24, tx("3a2c963801a17fa6b563cf4b")));
	// a game packet arriving instead
	std::string game = bytes("4f457403000000030000000000000000000000000000");
	CHECK(!mappedAddress((const u8 *)game.data(), game.size(), tx("3a2c963801a17fa6b563cf4b")));
}

TEST_CASE("Online: an endpoint goes to JSON and back")
{
	Endpoint e;
	e.pub = parseAddress("94.4.137.143:39724");
	e.lan = { parseAddress("192.168.1.20:39724") };
	e.nat = "cone";
	Endpoint back = endpointFromJson(toJson(e));
	CHECK((back.pub && str(*back.pub) == "94.4.137.143:39724"));
	CHECK((back.lan.size() == 1 && str(back.lan[0]) == "192.168.1.20:39724"));
	CHECK(back.nat == "cone");
	CHECK_THROWS_AS(parseAddress("94.4.137.143"), BaseException);
	CHECK_THROWS_AS(parseAddress("300.1.1.1:5"), BaseException);
}

TEST_CASE("Online: a route is the address the joiner can reach")
{
	Endpoint host, me;
	host.pub = parseAddress("94.4.137.143:40000");
	host.lan = { parseAddress("192.168.1.20:40000") };
	// across the internet: the host's public address
	me.pub = parseAddress("81.2.3.4:50000");
	CHECK(str(*route(me, host)) == "94.4.137.143:40000");
	// behind the same router (or on the same machine): its LAN address
	me.pub = parseAddress("94.4.137.143:50000");
	CHECK(str(*route(me, host)) == "192.168.1.20:40000");
	// we don't know our own address: still the public one
	me.pub.reset();
	CHECK(str(*route(me, host)) == "94.4.137.143:40000");
	// nobody knows anything: nowhere
	CHECK(!route(me, Endpoint()));
}

// A timed out join names both networks and the likeliest reason, and no address.
TEST_CASE("Online: a timed out join names both networks and the likeliest reason")
{
	Endpoint me, host;
	me.pub = parseAddress("81.2.3.4:50000");
	host.pub = parseAddress("94.4.137.143:40000");
	auto says = [&](const char *mine, const char *theirs, const char *reason) {
		me.nat = mine;
		host.nat = theirs;
		const std::string said = unreachable("zeno", me, host);
		CHECK(said.find(std::string("Your network: ") + mine + "; theirs: " + theirs) != std::string::npos);
		CHECK(said.find(reason) != std::string::npos);
		CHECK((said.find("81.2.3.4") == std::string::npos && said.find("94.4.137.143") == std::string::npos));
	};
	says("symmetric", "cone", "changes ports");
	says("symmetric", "upnp", "looked reachable");
	says("cone", "unknown", "blocking UDP");
	says("cone", "cone", "usually connect");
	me.pub = parseAddress("94.4.137.143:50000");
	says("cone", "cone", "share a network");
}

// ArcLabs' answer to a waiting host: every joiner in it is heard.
TEST_CASE("Online: every joiner in a waiting host's answer is heard")
{
	std::vector<Knock> knocks = knocksFrom(R"({"knocks":[
		{"username":"zeno","endpoint":{"public":"81.2.3.4:50000","lan":[],"nat":"cone"},
			"relay":{"address":"1.2.3.4:3478","token":"body.mac"}},
		{"username":"terry","endpoint":{"public":null,"lan":[],"nat":"unknown"},"relay":null}]})");
	CHECK(knocks.size() == 2);
	CHECK((knocks[0].username == "zeno" && str(*knocks[0].endpoint.pub) == "81.2.3.4:50000"));
	CHECK((knocks[0].relay && knocks[0].relay->token == "body.mac"));
	CHECK((knocks[1].username == "terry" && !knocks[1].endpoint.pub && !knocks[1].relay));
	CHECK(knocksFrom(R"({"knocks":[]})").empty());
	CHECK_THROWS_AS(knocksFrom("{}"), BaseException);
}

TEST_CASE("Online: a relay pass is read from JSON")
{
	CHECK(!relayPassFromJson(Json::Value()));
	Json::Value value;
	value["address"] = "1.2.3.4:3478";
	CHECK_THROWS_AS(relayPassFromJson(value), BaseException);
	value["token"] = "body.mac";
	std::optional<RelayPass> pass = relayPassFromJson(value);
	CHECK((pass && str(pass->door) == "1.2.3.4:3478" && pass->token == "body.mac"));
}

// Two joiners on the way, one socket: each takes only the answers to its own token, from the relay.
TEST_CASE("Online: a relay hello takes only the answers to its own token")
{
	UDPSocket socket = UDPSocket::CreateEphemeral(false);
	const Address door = parseAddress("127.0.0.1:3478"), port = parseAddress("127.0.0.1:40001");
	RelayHello a({ { door, "body.mac-aaaaaaaa" }, socket.GetHandle() });
	RelayHello b({ { door, "body.mac-bbbbbbbb" }, socket.GetHandle() });
	auto says = [](RelayHello &hello, const Address &from, const std::string &text) {
		return hello.hear(from, reinterpret_cast<const u8 *>(text.data()), text.size());
	};
	using State = RelayHello::State;
	CHECK(!says(a, door, "TVRELAY!port 40001 bbbbbbbb"));
	CHECK(!says(a, port, "TVRELAY!port 40001 aaaaaaaa"));
	CHECK(!says(a, door, "TFPUNCH"));
	says(a, door, "TVRELAY!port 99999 aaaaaaaa");
	CHECK(a.state() == State::Asking);
	CHECK(says(a, door, "TVRELAY!port 40001 aaaaaaaa"));
	CHECK((a.state() == State::Entering && str(a.session()) == "127.0.0.1:40001"));
	CHECK(says(a, port, "TVRELAY!waiting aaaaaaaa"));
	CHECK(a.state() == State::Entered);
	CHECK(says(b, door, "TVRELAY!full bbbbbbbb"));
	CHECK(b.state() == State::Full);
}

// A server terra ran for this machine: its secret from here lets anyone in, under their name;
// from elsewhere, a wrong secret or another build, no one.
TEST_CASE("Online: a local gate admits by the run's secret")
{
	const std::string secret(64, 'a');
	Gate gate({ Api{}, "cody", "", "b1", secret });
	gate.begin({ 1, "zeno", secret, "b1", true });
	gate.begin({ 2, "zeno", secret, "b1", false });
	gate.begin({ 3, "zeno", "wrong", "b1", true });
	gate.begin({ 4, "zeno", secret, "b2", true });
	std::vector<Gate::Decision> d = gate.poll();
	CHECK(d.size() == 4);
	CHECK((d[0].peer == 1 && d[0].admit));
	CHECK((d[1].peer == 2 && !d[1].admit && d[1].reason.find("own machine") != std::string::npos));
	CHECK((d[2].peer == 3 && !d[2].admit));
	CHECK((d[3].peer == 4 && !d[3].admit));
}

namespace {

TxId tx(const char *hex)
{
	TxId id;
	for (int i = 0; i < 12; i++)
		id[i] = (u8)std::stoul(std::string(hex + 2 * i, 2), nullptr, 16);
	return id;
}

std::string bytes(const char *hex)
{
	std::string out;
	for (const char *p = hex; p[0] && p[1]; p += 2)
		out += (char)std::stoul(std::string(p, 2), nullptr, 16);
	return out;
}

} // namespace
