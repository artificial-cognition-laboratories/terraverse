// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/arms/table.h"

#include <json/json.h>
#include <map>

namespace arms {

namespace {
// (as Guns::tell names them; the rest are a pull a shot, as a semi-automatic is)
const std::map<std::string, Action> ACTIONS{ { "auto", Action::AUTO }, { "burst", Action::BURST }, { "draw", Action::DRAW } };
} // namespace

Gun gunOf(const Json::Value &told)
{
	Gun gun;
	gun.round = told["round"].asString();
	gun.shot = { .speed = told["speed"].asFloat(), .mass = told["mass"].asFloat(), .diameter = told["diameter"].asFloat() };
	gun.rate = told["rate"].asFloat();
	const auto action = ACTIONS.find(told["action"].asString());
	gun.action = action == ACTIONS.end() ? Action::SEMI : action->second;
	gun.pellets = (u16)told["pellets"].asUInt();
	gun.spread = told["spread"].asFloat();
	gun.spin = told["spin"].asFloat();
	gun.draw = told["draw"].asFloat();
	gun.mass = told["weight"].asFloat();
	gun.recoilless = told["recoilless"].asBool();
	return gun;
}

} // namespace arms
