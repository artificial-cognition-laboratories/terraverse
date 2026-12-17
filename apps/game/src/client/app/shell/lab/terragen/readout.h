// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include <json/json.h>
#include <map>
#include <memory>
#include <mutex>
#include <string>

namespace lab {

/*
	What the terragen lab's land is, where the page points (sprint 180, step 3): its height, what each of its parts
	adds there (the height with all on, less the height with that one off), and the grid cell under it (its setting,
	its province, its height before and after the wear, its uplift). Along a line too: a profile, each part's share
	at each step.

	It keeps its own worlds (the shown one, and one with each part off), apart from terragen::worldFor's few, so
	reading doesn't push out the world the planet's tiles are made from. Its verbs run on the bridge's worker
	(onAsync): the worlds are behind a lock, each read alone.
*/
class Readout
{
public:
	// At a place (radians), on the world `code` makes (with its tuning: its parts as shown)
	Json::Value at(const terragen::WorldCode &code, double latitude, double longitude);
	// `samples` places from one place to another along the great circle (radians), each as at() gives its heights
	Json::Value profile(const terragen::WorldCode &code, double fromLatitude, double fromLongitude, double toLatitude,
			double toLongitude, int samples);

private:
	// a world, made the first time it's asked for (by its key): `code` with the part called `off` turned off (none)
	std::shared_ptr<const terragen::World> world(const terragen::WorldCode &code, const std::string &off);
	std::mutex m_lock;
	std::string m_for; // the shown world's key: the worlds below are its
	std::map<std::string, std::shared_ptr<const terragen::World>> m_worlds;
};

} // namespace lab
