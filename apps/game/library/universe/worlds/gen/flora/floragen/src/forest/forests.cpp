// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/forest/forests.h"
#include <stdexcept>

namespace flora {

Forests::Forests(std::shared_ptr<const Table> species) : m_species(std::move(species))
{
	if (!m_species)
		throw std::invalid_argument("flora::Forests: no species table");
}

const Forest &Forests::of(uint32_t world_seed) const
{
	std::lock_guard<std::mutex> hold(m_lock);
	auto it = m_forests.find(world_seed);
	if (it == m_forests.end())
		it = m_forests.emplace(world_seed, std::make_unique<const Forest>(world_seed, *m_species)).first;
	return *it->second;
}

} // namespace flora
