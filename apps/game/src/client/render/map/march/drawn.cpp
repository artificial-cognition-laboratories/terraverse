// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/march/drawn.h"
#include <IVideoDriver.h>

namespace march {

std::unique_ptr<Drawn> Drawn::upload(const std::shared_ptr<Pool> &pool, const Field &field)
{
	std::unique_ptr<Drawn> d(new Drawn(pool));
	d->m_heights = pool->take(Pool::Kind::Heights, field.heights.data());
	d->m_looks = pool->take(Pool::Kind::Looks, field.looks.data());
	d->m_light = pool->take(Pool::Kind::Light, field.light.data());
	d->m_tiles = field.tiles;
	d->m_place = field.place;
	d->m_low = field.low;
	d->m_high = field.high;
	for (size_t p = 0; p < field.parts.size(); p++)
		for (int k = 0; k < 2; k++)
			d->m_spans[2 * p + k] = field.parts[p][k];
	return d;
}

Drawn::~Drawn()
{
	if (m_heights)
		m_pool->give(Pool::Kind::Heights, m_heights);
	if (m_looks)
		m_pool->give(Pool::Kind::Looks, m_looks);
	if (m_light)
		m_pool->give(Pool::Kind::Light, m_light);
}

size_t Drawn::bytes() const
{
	return (size_t)ATLAS_W * ATLAS_H * 8 + (size_t)MAP_BLOCKSIZE * MAP_BLOCKSIZE * 4;
}

} // namespace march
