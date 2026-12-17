// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes.h"
#include <iostream>
#include <unordered_map>

/*
	Sward: the grass a node of ground keeps (sprint 170). Not a plant at a
	column (a sprig) but the ground's own stand: which grass (a plant id in
	its world's forest, flora::Forest::idOf, as a sprig's), how tall and how
	thick it stands, and what's been done to it. It takes no node: it rides
	the top of the ground node it's kept by, and goes when that node changes
	(Map::setNode, MapBlock::copyFrom). Everyone grows the same tufts from
	it, so a field's thousands of blades never cross the network.
*/
namespace sward {

// What's been done to it (harvest, a later sprint, writes the rest)
enum class State : u8 { Standing = 0 };

struct Sward
{
	u32 forest = 0;   // its world's seed (flora::Forest)
	u32 id = 0;       // flora::Forest::idOf
	u8 height = 0;    // sixteenths, from the ground to its heads' tops
	u8 density = 0;   // its tufts, of the most a node holds, /255
	State state = State::Standing;
	bool operator==(const Sward &o) const
	{
		return forest == o.forest && id == o.id && height == o.height && density == o.density && state == o.state;
	}
};

class Swards
{
public:
	const Sward *get(v3s16 rel) const;
	void set(v3s16 rel, const Sward &s) { m_swards[key(rel)] = s; }
	void erase(v3s16 rel) { m_swards.erase(key(rel)); }
	bool empty() const { return m_swards.empty(); }
	size_t size() const { return m_swards.size(); }

	template <class F>
	void each(const F &f) const
	{
		for (const auto &[k, s] : m_swards)
			f(unkey(k), s);
	}

	void serialize(std::ostream &os) const;
	void deSerialize(std::istream &is);

private:
	static u16 key(v3s16 rel);
	static v3s16 unkey(u16 k);
	std::unordered_map<u16, Sward> m_swards; // by the ground node it rides
};

} // namespace sward
