// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes_bloated.h"
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace headless {

/*
	What a body keeps in mind for its mind (sprint 210): places it's been told to remember by name, what was in a chest when
	it last looked, where it died. For as long as the body's in the world: what a mind keeps longer is its own to keep.
	Whether a mind has any of it is its fit's to say: it's reached only by skills (remember, places, forget), and goTo.
*/
class Memories
{
public:
	struct Place
	{
		v3f at;      // nodes
		double when; // s, the body's clock
	};
	struct Store
	{
		std::string what; // the block
		std::map<std::string, int> holds;
		double when;
	};

	void step(float dt) { m_now += dt; }
	double now() const { return m_now; }

	void remember(const std::string &name, const v3f &at) { places[name] = { .at = at, .when = m_now }; }
	void died(const v3f &at) { remember(DIED, at); }
	void looked(v3s16 at, const std::string &what, std::map<std::string, int> holds) { stores[at] = { .what = what, .holds = std::move(holds), .when = m_now }; }
	const Place *find(const std::string &name) const
	{
		const auto it = places.find(name);
		return it == places.end() ? nullptr : &it->second;
	}

	// Somewhere it's gone, for what it hasn't been to yet.
	void been(const v3f &at)
	{
		if (trail.size() >= 256)
			trail.erase(trail.begin());
		trail.push_back(at);
	}
	// Its places mean nothing here: another grid of its planet. (A teleport within one keeps them.)
	void crossed() { *this = Memories(m_now); }

	explicit Memories(double now = 0) : m_now(now) {}

	std::vector<v3f> trail;
	std::map<std::string, Place> places;
	std::map<v3s16, Store> stores;
	static constexpr const char *DIED = "where it died";

private:
	double m_now;
};

} // namespace headless
