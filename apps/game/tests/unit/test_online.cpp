// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/server/platform/online/endpoint.h"
#include "src/server/platform/online/gate.h"
#include "src/server/platform/online/knock.h"
#include "src/server/platform/online/relay.h"
#include "src/server/platform/online/stun.h"
#include "src/engine/platform/network/socket.h"

using namespace online;

class TestOnline : public TestBase
{
public:
	TestOnline() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestOnline"; }

	void runTests(IGameDef *gamedef);

	void testBindingRequest();
	void testRealAnswer();
	void testNotOurs();
	void testEndpointJson();
	void testRoute();
	void testUnreachable();
	void testKnocks();
	void testRelayPass();
	void testRelayHello();
	void testLocalGate();
};

static TestOnline g_test_instance;

void TestOnline::runTests(IGameDef *gamedef)
{
	TEST(testBindingRequest);
	TEST(testRealAnswer);
	TEST(testNotOurs);
	TEST(testEndpointJson);
	TEST(testRoute);
	TEST(testUnreachable);
	TEST(testKnocks);
	TEST(testRelayPass);
	TEST(testRelayHello);
	TEST(testLocalGate);
}

static TxId tx(const char *hex)
{
	TxId id;
	for (int i = 0; i < 12; i++)
		id[i] = (u8)std::stoul(std::string(hex + 2 * i, 2), nullptr, 16);
	return id;
}

static std::string bytes(const char *hex)
{
	std::string out;
	for (const char *p = hex; p[0] && p[1]; p += 2)
		out += (char)std::stoul(std::string(p, 2), nullptr, 16);
	return out;
}

void TestOnline::testBindingRequest()
{
	TxId id = tx("3a2c963801a17fa6b563cf4b");
	UASSERT(bindingRequest(id) == bytes("000100002112a4423a2c963801a17fa6b563cf4b"));
}

// stun.l.google.com's answer to that request, captured: XOR-MAPPED-ADDRESS
// 94.4.137.143:39724.
void TestOnline::testRealAnswer()
{
	TxId id = tx("3a2c963801a17fa6b563cf4b");
	std::string answer = bytes("0101000c2112a4423a2c963801a17fa6b563cf4b002000080001ba3e7f162dcd");
	auto seen = mappedAddress((const u8 *)answer.data(), answer.size(), id);
	UASSERT(seen.has_value());
	UASSERTEQ(std::string, str(*seen), "94.4.137.143:39724");
}

void TestOnline::testNotOurs()
{
	std::string answer = bytes("0101000c2112a4423a2c963801a17fa6b563cf4b002000080001ba3e7f162dcd");
	// another transaction's answer
	UASSERT(!mappedAddress((const u8 *)answer.data(), answer.size(), tx("000000000000000000000000")));
	// cut short
	UASSERT(!mappedAddress((const u8 *)answer.data(), 24, tx("3a2c963801a17fa6b563cf4b")));
	// a game packet arriving instead
	std::string game = bytes("4f457403000000030000000000000000000000000000");
	UASSERT(!mappedAddress((const u8 *)game.data(), game.size(), tx("3a2c963801a17fa6b563cf4b")));
}

void TestOnline::testEndpointJson()
{
	Endpoint e;
	e.pub = parseAddress("94.4.137.143:39724");
	e.lan = { parseAddress("192.168.1.20:39724") };
	e.nat = "cone";
	Endpoint back = endpointFromJson(toJson(e));
	UASSERT(back.pub && str(*back.pub) == "94.4.137.143:39724");
	UASSERT(back.lan.size() == 1 && str(back.lan[0]) == "192.168.1.20:39724");
	UASSERTEQ(std::string, back.nat, "cone");
	EXCEPTION_CHECK(BaseException, parseAddress("94.4.137.143"));
	EXCEPTION_CHECK(BaseException, parseAddress("300.1.1.1:5"));
}

void TestOnline::testRoute()
{
	Endpoint host, me;
	host.pub = parseAddress("94.4.137.143:40000");
	host.lan = { parseAddress("192.168.1.20:40000") };
	// across the internet: the host's public address
	me.pub = parseAddress("81.2.3.4:50000");
	UASSERTEQ(std::string, str(*route(me, host)), "94.4.137.143:40000");
	// behind the same router (or on the same machine): its LAN address
	me.pub = parseAddress("94.4.137.143:50000");
	UASSERTEQ(std::string, str(*route(me, host)), "192.168.1.20:40000");
	// we don't know our own address: still the public one
	me.pub.reset();
	UASSERTEQ(std::string, str(*route(me, host)), "94.4.137.143:40000");
	// nobody knows anything: nowhere
	UASSERT(!route(me, Endpoint()));
}

// A timed out join names both networks and the likeliest reason, and no address.
void TestOnline::testUnreachable()
{
	Endpoint me, host;
	me.pub = parseAddress("81.2.3.4:50000");
	host.pub = parseAddress("94.4.137.143:40000");
	auto says = [&](const char *mine, const char *theirs, const char *reason) {
		me.nat = mine;
		host.nat = theirs;
		const std::string said = unreachable("zeno", me, host);
		UASSERT(said.find(std::string("Your network: ") + mine + "; theirs: " + theirs) != std::string::npos);
		UASSERT(said.find(reason) != std::string::npos);
		UASSERT(said.find("81.2.3.4") == std::string::npos && said.find("94.4.137.143") == std::string::npos);
	};
	says("symmetric", "cone", "changes ports");
	says("symmetric", "upnp", "looked reachable");
	says("cone", "unknown", "blocking UDP");
	says("cone", "cone", "usually connect");
	me.pub = parseAddress("94.4.137.143:50000");
	says("cone", "cone", "share a network");
}

// ArcLabs' answer to a waiting host: every joiner in it is heard.
void TestOnline::testKnocks()
{
	std::vector<Knock> knocks = knocksFrom(R"({"knocks":[
		{"username":"zeno","endpoint":{"public":"81.2.3.4:50000","lan":[],"nat":"cone"},
			"relay":{"address":"1.2.3.4:3478","token":"body.mac"}},
		{"username":"terry","endpoint":{"public":null,"lan":[],"nat":"unknown"},"relay":null}]})");
	UASSERTEQ(size_t, knocks.size(), 2);
	UASSERT(knocks[0].username == "zeno" && str(*knocks[0].endpoint.pub) == "81.2.3.4:50000");
	UASSERT(knocks[0].relay && knocks[0].relay->token == "body.mac");
	UASSERT(knocks[1].username == "terry" && !knocks[1].endpoint.pub && !knocks[1].relay);
	UASSERT(knocksFrom(R"({"knocks":[]})").empty());
	EXCEPTION_CHECK(BaseException, knocksFrom("{}"));
}

void TestOnline::testRelayPass()
{
	UASSERT(!relayPassFromJson(Json::Value()));
	Json::Value value;
	value["address"] = "1.2.3.4:3478";
	EXCEPTION_CHECK(BaseException, relayPassFromJson(value));
	value["token"] = "body.mac";
	std::optional<RelayPass> pass = relayPassFromJson(value);
	UASSERT(pass && str(pass->door) == "1.2.3.4:3478" && pass->token == "body.mac");
}

// Two joiners on the way, one socket: each takes only the answers to its own token, from the relay.
void TestOnline::testRelayHello()
{
	UDPSocket socket = UDPSocket::CreateEphemeral(false);
	const Address door = parseAddress("127.0.0.1:3478"), port = parseAddress("127.0.0.1:40001");
	RelayHello a({ { door, "body.mac-aaaaaaaa" }, socket.GetHandle() });
	RelayHello b({ { door, "body.mac-bbbbbbbb" }, socket.GetHandle() });
	auto says = [](RelayHello &hello, const Address &from, const std::string &text) {
		return hello.hear(from, reinterpret_cast<const u8 *>(text.data()), text.size());
	};
	using State = RelayHello::State;
	UASSERT(!says(a, door, "TVRELAY!port 40001 bbbbbbbb"));
	UASSERT(!says(a, port, "TVRELAY!port 40001 aaaaaaaa"));
	UASSERT(!says(a, door, "TFPUNCH"));
	says(a, door, "TVRELAY!port 99999 aaaaaaaa");
	UASSERT(a.state() == State::Asking);
	UASSERT(says(a, door, "TVRELAY!port 40001 aaaaaaaa"));
	UASSERT(a.state() == State::Entering && str(a.session()) == "127.0.0.1:40001");
	UASSERT(says(a, port, "TVRELAY!waiting aaaaaaaa"));
	UASSERT(a.state() == State::Entered);
	UASSERT(says(b, door, "TVRELAY!full bbbbbbbb"));
	UASSERT(b.state() == State::Full);
}

// A server terra ran for this machine: its secret from here lets anyone in, under their name;
// from elsewhere, a wrong secret or another build, no one.
void TestOnline::testLocalGate()
{
	const std::string secret(64, 'a');
	Gate gate({ Api{}, "cody", "", "b1", secret });
	gate.begin({ 1, "zeno", secret, "b1", true });
	gate.begin({ 2, "zeno", secret, "b1", false });
	gate.begin({ 3, "zeno", "wrong", "b1", true });
	gate.begin({ 4, "zeno", secret, "b2", true });
	std::vector<Gate::Decision> d = gate.poll();
	UASSERTEQ(size_t, d.size(), 4);
	UASSERT(d[0].peer == 1 && d[0].admit);
	UASSERT(d[1].peer == 2 && !d[1].admit && d[1].reason.find("own machine") != std::string::npos);
	UASSERT(d[2].peer == 3 && !d[2].admit);
	UASSERT(d[3].peer == 4 && !d[3].admit);
}
