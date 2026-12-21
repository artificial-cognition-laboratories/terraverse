// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/vendors/doctest/doctest.h"

#include "library/render/space/air/air.h"
#include "library/universe/space/system/system.h"
#include <cmath>
#include <string>

using terragen::System;
using terragen::SystemSpec;

/*
	The air (air/*): Earth's gases come out at the measured numbers, a body with
	no air has none, the sky over Earth is blue and its low sun red, and resizing
	an air keeps how much of it is overhead.
*/

namespace {

air::Medium homeMedium(const std::string &id)
{
	const System system(SystemSpec::home());
	for (size_t b = 0; b < system.spec().bodies.size(); b++)
		if (system.spec().bodies[b].id == id)
			return air::mediumOf(system.cards()[b], system.radius(b), system.spec().star.type);
	throw std::invalid_argument("no body " + id);
}

} // namespace

TEST_CASE("Air: Earth's gases come out at the measured numbers")
{
	const air::Medium m = homeMedium("earth");
	// Penndorf's sea-level figure at 550 nm is 1.16e-5 per m, at 1013 mbar and 288 K. λ⁻⁴ sets the others.
	const System system(SystemSpec::home());
	for (size_t i = 0; i < system.spec().bodies.size(); i++)
		if (system.spec().bodies[i].id == "earth") {
			const double bar = (double)system.cards()[i].pressure / terragen::ONE;
			const double kelvin = (double)system.cards()[i].temperature / terragen::ONE;
			const double standard = m.rayleigh[1] * (1.013 / bar) * (kelvin / 288);
			CHECK(std::abs(standard - 1.16e-5) < 1e-6);
		}
	CHECK((m.rayleigh[2] / m.rayleigh[0] > 5 && m.rayleigh[2] / m.rayleigh[0] < 6));
	CHECK((m.rayleigh_height > 8000 && m.rayleigh_height < 9000));
	CHECK(m.ozone[1] > m.ozone[2]);
}

TEST_CASE("Air: a body with no air has none")
{
	CHECK(homeMedium("moon").none());
	CHECK_THROWS_AS(air::Tables{ homeMedium("moon") }, std::invalid_argument);
}

TEST_CASE("Air: the sky is blue and the low sun red")
{
	const air::Tables t(homeMedium("earth"));
	const air::Rgb zenith = t.sky(0, { 0, 1, 0 }, { 0.5, 0.86, 0 });
	CHECK((zenith[2] > zenith[1] && zenith[1] > zenith[0]));
	const air::Rgb high = t.transmittance(0, 1), low = t.transmittance(0, 0.03);
	CHECK(high[0] > 0.8);
	CHECK((low[0] > low[1] && low[1] > low[2]));
	CHECK(low[2] < 0.1);
	const air::Rgb night = t.transmittance(0, -0.2);
	CHECK(night[0] == 0);
	// from above the air there's nothing left in the way, looking up
	const air::Rgb above = t.through(t.medium().top - t.medium().radius, { 0, 1, 0 });
	CHECK(above[0] > 0.999);
}

// (methane air's haze is what colours it; a cold world's air must not go green)
TEST_CASE("Air: methane haze is orange")
{
	const air::Tables t(homeMedium("nacre"));
	const air::Rgb up = t.sky(0, { 0, 1, 0 }, { 0.5, 0.86, 0 });
	CHECK((up[0] > up[1] && up[1] > up[2]));
}

// Venus's kind of air: dim, not black, and with the blue taken out
TEST_CASE("Air: thick air still lights")
{
	const System system(SystemSpec::home());
	terragen::BodyCard card = system.cards()[system.playable()];
	card.ocean = false;
	card.pressure = terragen::toFix(92);
	card.temperature = terragen::toFix(735);
	for (terragen::fix &g : card.gases)
		g = 0;
	card.gases[(int)terragen::Gas::CO2] = terragen::ONE;
	const air::Tables thick(air::mediumOf(card, system.radius(system.playable()), system.spec().star.type));
	const air::Rgb up = thick.sky(0, { 0, 1, 0 }, { 0, 1, 0 });
	CHECK(up[1] > 1e-3);
	CHECK(up[0] > up[2]);
	const air::Tables earth(homeMedium("earth"));
	CHECK(earth.diffuse()[1] == 0);
}

TEST_CASE("Air: the sky image by day and night")
{
	const air::Tables t(homeMedium("earth"));
	const air::SkyImage noon = air::skyImage(t, 0, 1.2, 14, { 1, 1, 1 });
	const air::SkyImage night = air::skyImage(t, 0, -0.5, 14, { 1, 1, 1 });
	CHECK(noon.rgba.size() == (size_t)air::SkyImage::W * air::SkyImage::H * 4);
	// the top row, looking away from the star: blue, with stars drowned; at night dark, stars out
	const size_t top = (size_t)(air::SkyImage::W - 1) * 4;
	CHECK((noon.rgba[top + 2] > noon.rgba[top] && noon.rgba[top + 2] > 100));
	CHECK(noon.rgba[top + 3] < 20);
	CHECK(night.rgba[top + 2] < 20);
	CHECK(night.rgba[top + 3] > 150);
	CHECK(noon.horizon[1] > 0.3);
	CHECK(night.sun[0] < 1e-6);
}

TEST_CASE("Air: the drawn and real horizons line up")
{
	const double right = M_PI / 2, drawn = 0.68, real = 0.08;
	CHECK(std::abs(air::realElevation(-drawn, drawn, real) + real) < 1e-12);
	CHECK(std::abs(air::realElevation(right, drawn, real) - right) < 1e-12);
	CHECK(std::abs(air::realElevation(-right, drawn, real) + right) < 1e-12);
	double last = -2;
	for (double e = -right; e <= right; e += 0.05) {
		const double r = air::realElevation(e, drawn, real);
		CHECK(r > last);
		last = r;
	}
}

TEST_CASE("Air: the rim image")
{
	const air::Tables t(homeMedium("earth"));
	const air::RimImage rim = air::rimImage(t, 0.5, 14);
	const auto at = [&](int x, int y, int c) { return (int)rim.rgb[((size_t)y * air::RimImage::W + x) * 3 + c]; };
	const int day = air::RimImage::W - 1, row = 6;
	CHECK(at(day, row, 2) > at(day, row, 0)); // blue by day
	CHECK(at(0, row, 2) < 10);                // nothing on the night side
	CHECK(at(day, row, 2) > at(day, air::RimImage::H - 1, 2)); // fading up and out
}

TEST_CASE("Air: the sun's tint")
{
	const air::Tables t(homeMedium("earth"));
	const air::Rgb noon = air::sunTint(t, 0, M_PI / 2), low = air::sunTint(t, 0, 0.03), dusk = air::sunTint(t, 0, -0.2);
	for (double v : noon)
		CHECK(std::abs(v - 1) < 1e-6);
	CHECK((low[0] > low[1] && low[1] > low[2]));
	CHECK(dusk[2] > dusk[0]);
}

TEST_CASE("Air: resizing an air keeps its column")
{
	const air::Medium real = homeMedium("earth");
	const air::Medium small = real.resized(1000, 100);
	const air::Tables a(real), b(small);
	const air::Rgb x = a.through(0, { 0, 1, 0 }), y = b.through(0, { 0, 1, 0 });
	for (int c = 0; c < 3; c++)
		CHECK(std::abs(x[c] - y[c]) < 0.03);
	CHECK(std::abs(small.top - 1800) < 1e-6);
}

TEST_CASE("Air: star colours")
{
	CHECK(std::abs(air::starColour(2)[0] - 1) < 1e-9); // the Sun is white
	const air::Rgb cool = air::starColour(0), hot = air::starColour(6);
	CHECK(cool[0] > cool[2]);
	CHECK(hot[2] > hot[0]);
}
