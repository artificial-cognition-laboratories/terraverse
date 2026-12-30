// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <vector>

namespace camera {

/*
	A smooth line through places, asked for by how far along it is: the same share of time is the
	same length wherever its places are, so a camera never speeds up where they're far apart.
	(A centripetal Catmull-Rom spline, which never loops or overshoots between close places.)
*/
class Path
{
public:
	explicit Path(std::vector<v3f> places); // at least one
	// `share` of the way along it, 0 to 1
	v3f at(float share) const;
	float length() const { return m_far.back(); }

private:
	v3f curve(size_t segment, float t) const;
	std::vector<v3f> m_places;
	std::vector<v3f> m_dots;   // the line, finely
	std::vector<float> m_far;  // how far along each dot is
};

} // namespace camera
