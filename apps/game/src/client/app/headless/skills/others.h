// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/skills/knowledge.h"
#include <map>
#include <string>
#include <vector>

namespace headless {

/*
	Everything that isn't ground, as a body knows of it (sprint 209): players, creatures, things dropped and machines,
	each as it was when it was last seen. A body that knows only what it's seen sees one that's in its view with nothing
	between, or that's near enough to hear; one that's gone out of sight is still where it was, for a while.
*/
class Others
{
public:
	struct Opts
	{
		Client &client;
		Knowledge &knowledge;
	};
	explicit Others(Opts o) : m_client(o.client), m_knowledge(o.knowledge) {}

	struct Other
	{
		u16 id;
		std::string kind; // player, creature, item, machine, block or thing
		std::string name;
		v3f at;           // nodes
		v3f going;        // nodes/s
		float tall;       // nodes
		int health;
		double seen;      // s, the body's clock: when it was last where this says
		std::string temper = ""; // a creature's (creatures/temper.h); "" for what has none
		bool threatens() const { return temper == "hostile"; }
	};

	void step(const navigate::Sight::Eye &eye, float dt);
	void moved() { m_known.clear(); }
	// A player spoke: a voice near enough to be heard says where they are, seen or not.
	void spoke(const std::string &player);
	// None: never seen, or not for too long.
	const Other *find(u16 id) const;
	// From the nearest out.
	std::vector<Other> near(const v3f &from, float within) const;
	// Whether one it knows of is there now, and alive: what's dead or gone out of the world isn't.
	bool there(u16 id) const;
	double ago(const Other &o) const { return m_now - o.seen; }

private:
	std::vector<Other> there(const v3f &from);
	struct Species { std::string name, temper; };
	const Species &species(u16 id, const std::string &body);
	void take(const std::vector<Other> &seen);

	Client &m_client;
	Knowledge &m_knowledge;
	std::map<u16, Other> m_known;
	std::map<u16, std::pair<size_t, Species>> m_species; // by id: its body's text's hash, and what it says it is
	std::future<std::vector<Other>> m_looking; // which of those there are seen
	double m_now = 0;
	double m_next = 0;
};

} // namespace headless
