// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/platform/online/relay.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/network/socket.h"
#include "src/server/platform/online/endpoint.h"
#include "src/server/platform/online/stun.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/system/porting.h"
#include <algorithm>

namespace online {

// The wire is apps/relay/src/wire.ts.
static const std::string HELLO = "TVRELAY?", ANSWER = "TVRELAY!", PORT = "port ";
static const u64 RETRY_MS = 250, KEEP_MS = 1000, ENTER_MS = 1500;

// "port 40001" → 40001; nullopt for anything else.
static std::optional<u16> portIn(const std::string &answer);

std::optional<RelayPass> relayPassFromJson(const Json::Value &value)
{
	if (value.isNull())
		return std::nullopt;
	if (!value.isObject() || !value["address"].isString() || !value["token"].isString())
		throw BaseException("online: a relay pass needs an address and a token");
	return RelayPass{ parseAddress(value["address"].asString()), value["token"].asString() };
}

RelayHello::RelayHello(Opts opts) : m_opts(std::move(opts)) {}

void RelayHello::step(u64 now)
{
	if (m_state == State::Full || now < m_next)
		return;
	const std::string hello = HELLO + m_opts.pass.token;
	sendRaw(m_opts.handle, m_state == State::Asking ? m_opts.pass.door : m_session, hello.data(), hello.size());
	m_next = now + (m_state == State::Entered ? KEEP_MS : RETRY_MS);
}

bool RelayHello::hear(const Address &sender, const u8 *data, size_t size)
{
	// "TVRELAY!<answer> <our token's end>"
	const std::string text(reinterpret_cast<const char *>(data), size);
	const std::string &token = m_opts.pass.token;
	const std::string tail = " " + token.substr(token.size() - std::min<size_t>(token.size(), 8));
	if (size < ANSWER.size() + tail.size() || text.compare(0, ANSWER.size(), ANSWER) != 0 ||
			text.compare(size - tail.size(), tail.size(), tail) != 0)
		return false;
	const std::string answer = text.substr(ANSWER.size(), size - ANSWER.size() - tail.size());

	if (sender == m_opts.pass.door) {
		if (m_state != State::Asking)
			return true; // a repeat
		if (answer == "full") {
			m_state = State::Full;
		} else if (std::optional<u16> port = portIn(answer)) {
			m_session = m_opts.pass.door;
			m_session.setPort(*port);
			m_state = State::Entering;
			m_next = 0;
		}
		return true;
	}
	if ((m_state != State::Entering && m_state != State::Entered) || !(sender == m_session))
		return false;
	if (answer == "waiting" || answer == "ready")
		m_state = State::Entered;
	return true;
}

std::optional<RelayRoute> enterRelay(const RelayPass &pass)
{
	auto socket = std::make_shared<UDPSocket>(UDPSocket::CreateEphemeral(false));
	socket->setTimeoutMs(50);
	RelayHello hello({ /*pass*/ pass, /*handle*/ socket->GetHandle() });
	const u64 until = porting::getTimeMs() + ENTER_MS;
	u8 buffer[512];
	while (porting::getTimeMs() < until) {
		hello.step(porting::getTimeMs());
		Address sender;
		int got = socket->Receive(sender, buffer, sizeof(buffer));
		if (got > 0)
			hello.hear(sender, buffer, got);
		if (hello.state() == RelayHello::State::Entered)
			return RelayRoute{ socket, hello.session() };
		if (hello.state() == RelayHello::State::Full) {
			warningstream << "online: the relay is full" << std::endl;
			return std::nullopt;
		}
	}
	warningstream << "online: the relay at " << str(pass.door) << " didn't answer" << std::endl;
	return std::nullopt;
}

static std::optional<u16> portIn(const std::string &answer)
{
	const std::string digits = answer.compare(0, PORT.size(), PORT) == 0 ? answer.substr(PORT.size()) : "";
	if (digits.empty() || digits.size() > 5 || digits.find_first_not_of("0123456789") != std::string::npos)
		return std::nullopt;
	const int port = std::stoi(digits);
	return port > 0 && port <= 65535 ? std::optional<u16>(port) : std::nullopt;
}

} // namespace online
