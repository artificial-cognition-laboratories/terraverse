// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/gait/chain.h"
#include <cmath>

namespace fauna {

Chain::Chain(Opts opts) :
	m_opts(std::move(opts))
{}

const std::vector<v3f> &Chain::step(float dt, v3f root, v3f rest)
{
	const size_t n = m_opts.lengths.size();
	if (m_points.size() != n + 1) {
		m_points.assign(n + 1, root);
		for (size_t i = 0; i < n; i++)
			m_points[i + 1] = m_points[i] + rest * m_opts.lengths[i];
		return m_points;
	}
	m_points[0] = root;
	for (size_t i = 0; i < n; i++) {
		const float len = m_opts.lengths[i];
		const v3f hung = m_points[i] + rest * len;
		// each segment further out answers more slowly, so a swing travels down it
		const float ease = 1 - std::exp(-dt * m_opts.stiffness / (1 + 0.6f * float(i)));
		v3f at = m_points[i + 1] + (hung - m_points[i + 1]) * ease;
		v3f dir = at - m_points[i];
		if (dir.getLengthSQ() < 1e-12f)
			dir = rest;
		dir.normalize();
		m_points[i + 1] = m_points[i] + dir * len;
	}
	return m_points;
}

} // namespace fauna
