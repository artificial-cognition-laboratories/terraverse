// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#include "tests/unit/unit.h"

#include <memory>
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/network/address.h"
#include "src/engine/platform/network/socket.h"

TEST_CASE("Address: a new address is invalid, and the any addresses are valid and any")
{
	Address tmp;

	CHECK(!tmp.isValid());
	CHECK(tmp.getFamily() == 0);

	tmp = Address(static_cast<u32>(0), 0);
	CHECK(tmp.isValid());
	CHECK(tmp.getFamily() == AF_INET);
	CHECK(tmp.isAny());

	tmp = Address(static_cast<IPv6AddressBytes*>(nullptr), 0);
	CHECK(tmp.isValid());
	CHECK(tmp.getFamily() == AF_INET6);
	CHECK(tmp.isAny());
}

TEST_CASE("Address: 127.x.x.x and ::1 are localhost, nothing else is")
{
	// v4
	CHECK(Address(127, 0, 0, 1, 0).isLocalhost());
	CHECK(Address(127, 254, 12, 99, 0).isLocalhost());
	CHECK(Address(127, 188, 255, 247, 0).isLocalhost());
	CHECK(!Address(126, 255, 255, 255, 0).isLocalhost());
	CHECK(!Address(128, 0, 0, 0, 0).isLocalhost());
	CHECK(!Address(1, 0, 0, 0, 0).isLocalhost());
	CHECK(!Address(255, 255, 255, 255, 0).isLocalhost());
	CHECK(!Address(36, 45, 99, 158, 0).isLocalhost());
	CHECK(!Address(172, 45, 37, 68, 0).isLocalhost());

	// v6
	auto ipv6Bytes = std::make_unique<IPv6AddressBytes>();
	std::vector<u8> ipv6RawAddr = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
	memcpy(ipv6Bytes->bytes, &ipv6RawAddr[0], 16);
	CHECK(Address(ipv6Bytes.get(), 0).isLocalhost());

	ipv6RawAddr = {16, 34, 0, 0, 0, 0, 29, 0, 0, 0, 188, 0, 0, 0, 0, 14};
	memcpy(ipv6Bytes->bytes, &ipv6RawAddr[0], 16);
	CHECK(!Address(ipv6Bytes.get(), 0).isLocalhost());
}

TEST_CASE("Address: an empty name is any, and localhost resolves to localhost")
{
	// Empty test
	{
		Address tmp(1, 2, 3, 4, 5);
		tmp.Resolve("");

		CHECK(tmp.isValid());
		CHECK(tmp.isAny());
	}

	// Localhost test
	Address result, fallback;
	result.Resolve("localhost", &fallback);

	CHECK(result.isValid());
	CHECK(result.isLocalhost());

	if (fallback.isValid()) {
		CHECK(fallback.isLocalhost());

		// the result should be ::1 and 127.0.0.1 so the fallback addr should be
		// of a different family
		CHECK(result.getFamily() != fallback.getFamily());
	} else if (g_settings->getBool("enable_ipv6")) {
		warningstream << "Couldn't verify Address::Resolve fallback (no IPv6?)"
			<< std::endl;
	}
}

TEST_CASE("Address: addresses are written as text")
{
	// IPv4 tests
	CHECK(Address(127, 0, 0, 1, 0).serializeString() == "127.0.0.1");
	CHECK(Address(192, 168, 1, 1, 0).serializeString() == "192.168.1.1");
	CHECK(Address(0, 0, 0, 0, 0).serializeString() == "0.0.0.0");
	CHECK(Address(255, 255, 255, 255, 0).serializeString() == "255.255.255.255");

	// IPv6 tests
	auto ipv6Bytes = std::make_unique<IPv6AddressBytes>();
	// ::1 (localhost)
	std::vector<u8> ipv6RawAddr = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
	memcpy(ipv6Bytes->bytes, &ipv6RawAddr[0], 16);
	CHECK(Address(ipv6Bytes.get(), 0).serializeString() == "::1");

	// :: (any)
	ipv6RawAddr = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
	memcpy(ipv6Bytes->bytes, &ipv6RawAddr[0], 16);
	CHECK(Address(ipv6Bytes.get(), 0).serializeString() == "::");

	// fe80::1 (link-local)
	ipv6RawAddr = {0xfe, 0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
	memcpy(ipv6Bytes->bytes, &ipv6RawAddr[0], 16);
	CHECK(Address(ipv6Bytes.get(), 0).serializeString() == "fe80::1");
}
