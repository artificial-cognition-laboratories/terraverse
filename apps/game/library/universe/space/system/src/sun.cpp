// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/space/system/src/sun.h"
#include <array>
#include <cstddef>

namespace terragen {

fix declination(fix tilt_degrees, fix date)
{
	fix tilt = (fix)(((int64_t)tilt_degrees * PI) / toFix(180));
	return mul(tilt, sin(mul(TWO_PI, date)));
}

fix elevation(fix latitude, fix decl, fix hour)
{
	fix sl, cl, sd, cd;
	sincos(latitude, sl, cl);
	sincos(decl, sd, cd);
	fix up = mul(sl, sd) + mul(mul(cl, cd), cos(mul(TWO_PI, hour - HALF)));
	return HALF_PI - acos(clamp(up, -ONE, ONE));
}

// The sun's half-arc above the horizon, radians: cos h = −tan φ · tan δ,
// clamped at polar day (h = π) and polar night (h = 0).
static fix halfArc(fix sl, fix cl, fix sd, fix cd)
{
	fix num = -mul(sl, sd), den = mul(cl, cd);
	if (den <= 0 || num >= den)
		return num >= 0 ? 0 : PI;
	if (num <= -den)
		return PI;
	return acos(div(num, den));
}

fix dayShare(fix latitude, fix decl)
{
	fix sl, cl, sd, cd;
	sincos(latitude, sl, cl);
	sincos(decl, sd, cd);
	return div(halfArc(sl, cl, sd, cd), PI);
}

// Insolation from the sines and cosines of latitude and declination
static fix insolationOf(fix sl, fix cl, fix sd, fix cd)
{
	fix h = halfArc(sl, cl, sd, cd);
	return mul(mul(h, sl), sd) + mul(mul(cl, cd), sin(h));
}

fix insolation(fix latitude, fix decl)
{
	fix sl, cl, sd, cd;
	sincos(latitude, sl, cl);
	sincos(decl, sd, cd);
	return insolationOf(sl, cl, sd, cd);
}

fix annualInsolation(fix latitude, fix tilt_degrees)
{
	// asked over and over of one place (a column, a climate's cell)
	constexpr int SAMPLES = 16;
	thread_local fix last_latitude = 0, last_tilt = -1, last = 0;
	if (latitude == last_latitude && tilt_degrees == last_tilt)
		return last;
	// (the year's declinations depend only on the tilt: worked out once for it)
	thread_local fix decl_tilt = -1;
	thread_local std::array<fix, SAMPLES> sds, cds;
	if (tilt_degrees != decl_tilt) {
		for (int i = 0; i < SAMPLES; i++)
			sincos(declination(tilt_degrees, ratio(2 * i + 1, 2 * SAMPLES)), sds[(std::size_t)i], cds[(std::size_t)i]);
		decl_tilt = tilt_degrees;
	}
	fix sl, cl;
	sincos(latitude, sl, cl);
	fix sum = 0;
	for (int i = 0; i < SAMPLES; i++)
		sum += insolationOf(sl, cl, sds[(std::size_t)i], cds[(std::size_t)i]);
	last_latitude = latitude;
	last_tilt = tilt_degrees;
	return last = sum / SAMPLES;
}

} // namespace terragen
