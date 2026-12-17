// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/forest/forest.h"
#include <map>
#include <memory>
#include <mutex>

/*
	A world's species' forests (sprint 176), one for each world seed asked (each body of an atlas is a world of its
	own): made on first asking and kept. Everyone of a process who grows the world's plants asks one of these, so each
	world's lineages are drawn once. Thread-safe.
*/
namespace flora {

class Forests
{
public:
	explicit Forests(std::shared_ptr<const Table> species);

	const Forest &of(uint32_t world_seed) const;
	// its species, as each side's forests are made from (a generator makes its own, its kept plants its own)
	const std::shared_ptr<const Table> &species() const { return m_species; }

private:
	std::shared_ptr<const Table> m_species;
	mutable std::mutex m_lock;
	mutable std::map<uint32_t, std::unique_ptr<const Forest>> m_forests; // by world seed
};

} // namespace flora
