// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <string>

class PlayerSAO;

namespace arms {

class Detonators;
class Guns;
class Throws;

/*
	What a player's client asks of arms (sprint 154), by the page's event name: a shot, a reload, a throw, a
	detonation, each with where they aim ({ "aim": [x, y, z] }, a unit vector, where it's needed).
*/
class Requests
{
public:
	struct Opts
	{
		Guns &guns;
		Throws &throws;
		Detonators &detonators;
	};
	explicit Requests(Opts o) : o(o) {}

	// Answered, if it's one of arms' (true); false for an event that isn't.
	bool answer(PlayerSAO &who, const std::string &name, const Json::Value &payload);

private:
	Opts o;
};

} // namespace arms
