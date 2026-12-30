// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <string>

class PlayerSAO;

namespace arms {

class Detonators;
class Guns;
class Spouts;
class Throws;

/*
	What a player's client asks of arms (sprint 154), by the page's event name: a shot, a bow drawn, a reload, a throw, a
	detonation, a spout poured or filled (sprint 189: the same events as a gun's), each with where they aim ({ "aim": [x, y, z] }, a unit vector, where it's needed).
*/
class Requests
{
public:
	struct Opts
	{
		Guns &guns;
		Throws &throws;
		Detonators &detonators;
		Spouts &spouts;
	};
	explicit Requests(Opts o) : o(o) {}

	// Answered, if it's one of arms' (true); false for an event that isn't.
	bool answer(PlayerSAO &who, const std::string &name, const Json::Value &payload);

private:
	Opts o;
};

} // namespace arms
