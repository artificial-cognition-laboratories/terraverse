// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2018 nerzhul, Loic BLOT <loic.blot@unix-experience.fr>

#include "tests/unit/unit.h"

#include "src/server/server.h"
#include "tests/unit/mock_server.h"

#include "src/engine/platform/util/text/string.h"
#include "src/engine/platform/util/data/serialize.h"

// Server::ShutdownState's insides are open to a class of this name (server.h: friend class TestServerShutdownState),
// so the cases reach them through it.
class TestServerShutdownState {
public:
	static void init()
	{
		Server::ShutdownState ss;
		CHECK(!ss.is_requested);
		CHECK(!ss.should_reconnect);
		CHECK(ss.message.empty());
		CHECK(ss.m_timer == 0.0f);
	}

	static void reset()
	{
		Server::ShutdownState ss;
		ss.reset();
		CHECK(!ss.is_requested);
		CHECK(!ss.should_reconnect);
		CHECK(ss.message.empty());
		CHECK(ss.m_timer == 0.0f);
	}

	static void trigger()
	{
		Server::ShutdownState ss;
		ss.trigger(3.0f, "testtrigger", true);
		CHECK(!ss.is_requested);
		CHECK(ss.should_reconnect);
		CHECK(ss.message == "testtrigger");
		CHECK(ss.m_timer == 3.0f);
	}

	static void tick()
	{
		auto server = std::make_unique<MockServer>();
		Server::ShutdownState ss;
		ss.trigger(28.0f, "testtrigger", true);
		ss.tick(0.0f, server.get());

		// Tick with no time should not change anything
		CHECK(!ss.is_requested);
		CHECK(ss.should_reconnect);
		CHECK(ss.message == "testtrigger");
		CHECK(ss.m_timer == 28.0f);

		// Tick 2 seconds
		ss.tick(2.0f, server.get());
		CHECK(!ss.is_requested);
		CHECK(ss.should_reconnect);
		CHECK(ss.message == "testtrigger");
		CHECK(ss.m_timer == 26.0f);

		// Tick remaining seconds + additional expire
		ss.tick(26.1f, server.get());
		CHECK(ss.is_requested);
		CHECK(ss.should_reconnect);
		CHECK(ss.message == "testtrigger");
		CHECK(ss.m_timer == 0.0f);
	}
};

TEST_CASE("ServerShutdownState: a new state requests nothing") { TestServerShutdownState::init(); }
TEST_CASE("ServerShutdownState: reset clears it") { TestServerShutdownState::reset(); }
TEST_CASE("ServerShutdownState: trigger sets the timer and message without requesting yet") { TestServerShutdownState::trigger(); }
TEST_CASE("ServerShutdownState: ticks count the timer down to the request") { TestServerShutdownState::tick(); }
