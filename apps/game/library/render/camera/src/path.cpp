// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/camera/src/path.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace camera {

namespace {
constexpr int DOTS = 64; // a segment's
}

Path::Path(std::vector<v3f> places)
{
	if (places.empty())
		throw std::invalid_argument("a camera's path has no places");
	for (const v3f &p : places) // (two the same in a row are one: a spline can't turn on nothing)
		if (m_places.empty() || (p - m_places.back()).getLength() > 1e-4f)
			m_places.push_back(p);
	m_dots.push_back(m_places.front());
	for (size_t s = 0; s + 1 < m_places.size(); s++)
		for (int i = 1; i <= DOTS; i++)
			m_dots.push_back(curve(s, i / (float)DOTS));
	m_far.push_back(0);
	for (size_t i = 1; i < m_dots.size(); i++)
		m_far.push_back(m_far.back() + (m_dots[i] - m_dots[i - 1]).getLength());
}

v3f Path::at(float share) const
{
	const float want = std::clamp(share, 0.f, 1.f) * length();
	const size_t after = std::lower_bound(m_far.begin(), m_far.end(), want) - m_far.begin();
	if (after == 0)
		return m_dots.front();
	const float t = (want - m_far[after - 1]) / std::max(m_far[after] - m_far[after - 1], 1e-9f);
	return m_dots[after - 1] + (m_dots[after] - m_dots[after - 1]) * t;
}

v3f Path::curve(size_t s, float t) const
{
	const v3f p1 = m_places[s], p2 = m_places[s + 1];
	// past its ends, the line carried straight on
	const v3f p0 = s > 0 ? m_places[s - 1] : p1 * 2.f - p2;
	const v3f p3 = s + 2 < m_places.size() ? m_places[s + 2] : p2 * 2.f - p1;
	const auto knot = [](const v3f &a, const v3f &b) { return std::sqrt((b - a).getLength()); };
	const float t0 = 0, t1 = t0 + knot(p0, p1), t2 = t1 + knot(p1, p2), t3 = t2 + knot(p2, p3);
	const float u = t1 + (t2 - t1) * t;
	const auto mix = [u](const v3f &a, const v3f &b, float ta, float tb) { return a * ((tb - u) / (tb - ta)) + b * ((u - ta) / (tb - ta)); };
	const v3f a1 = mix(p0, p1, t0, t1), a2 = mix(p1, p2, t1, t2), a3 = mix(p2, p3, t2, t3);
	return mix(mix(a1, a2, t0, t2), mix(a2, a3, t1, t3), t1, t2);
}

} // namespace camera
