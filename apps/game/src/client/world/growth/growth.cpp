// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/growth/growth.h"
#include "src/engine/build/define/content/nodedef.h"
#include <algorithm>

namespace growth {

void Growth::boot(const NodeDefManager &ndef)
{
	auto table = std::make_shared<crops::Crops>(crops::Crops::boot(crops::Crops::shipped()));
	table->resolve(ndef);
	m_crops = std::move(table);
}

void Growth::meshing(v3s16 mesh, const std::vector<std::pair<v3s16, plot::Plot>> &plots, u32 now)
{
	m_due.erase(mesh);
	if (!m_crops)
		return;
	std::optional<u32> soonest;
	for (const auto &[at, plot] : plots)
		for (const plot::Spot &s : plot.spots)
			if (const std::optional<u32> next = m_crops->next(s, now))
				soonest = soonest ? std::min(*soonest, *next) : *next;
	if (soonest)
		m_due[mesh] = *soonest;
}

std::vector<v3s16> Growth::due(u32 now)
{
	std::vector<v3s16> out;
	for (auto it = m_due.begin(); it != m_due.end();)
		if (it->second <= now) {
			out.push_back(it->first);
			it = m_due.erase(it);
		} else
			++it;
	return out;
}

} // namespace growth
