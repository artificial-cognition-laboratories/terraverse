// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/terragen/readout.h"
#include <algorithm>
#include <cmath>

namespace lab {

namespace {

using namespace terragen;

// A place on the unit sphere (radians), as the planetarium's camera lays them (y up, longitude toward +z)
Place placeAt(double latitude, double longitude);
// A column's height over the sea, blocks (its sixteenths)
double heightOf(const Ground &g);
// The land's parts: the tuning's parts.* knobs, as they're named on the page
std::vector<std::string> partNames();
double blocks(fix f) { return (double)f / ONE; }

} // namespace

Json::Value Readout::at(const WorldCode &code, double latitude, double longitude)
{
	std::lock_guard hold(m_lock);
	const Place place = placeAt(latitude, longitude);
	const std::shared_ptr<const World> shown = world(code, "");
	const Ground g = shown->ground(place, shown->sunlight(place, std::nullopt));
	Json::Value out;
	out["latitude"] = latitude;
	out["longitude"] = longitude;
	out["height"] = heightOf(g);
	out["water"] = g.kind == Water::None ? Json::Value() : Json::Value(g.water);
	Json::Value parts(Json::objectValue);
	for (const std::string &name : partNames()) {
		const std::shared_ptr<const World> without = world(code, name);
		if (!without)
			continue; // (off already: it adds nothing)
		parts[name] = heightOf(g) - heightOf(without->ground(place, without->sunlight(place, std::nullopt)));
	}
	out["parts"] = parts;
	// the grid cell under it: what its history made it, and the land it left there
	const Grid &grid = shown->grid();
	const int32_t c = shown->cell(place);
	const fix scale = heightScale(code);
	Json::Value cell;
	cell["index"] = c;
	cell["setting"] = SETTINGS[(int)grid.setting[c]].name;
	cell["province"] = PROVINCE_NAMES[(int)grid.province[c]];
	cell["raised"] = blocks(mul(grid.base[c], scale));   // as the plates left it
	cell["worn"] = blocks(mul(grid.eroded[c], scale));   // after the erosion
	cell["belt"] = blocks(grid.tectonics.belt[c]);        // 0..1: how much a range is rising here
	cell["oldness"] = blocks(grid.tectonics.oldness[c]); // 0..1: how long since it last rose
	cell["rain"] = blocks(grid.rain(c));
	out["cell"] = cell;
	return out;
}

Json::Value Readout::profile(const WorldCode &code, double fromLatitude, double fromLongitude, double toLatitude,
		double toLongitude, int samples)
{
	std::lock_guard hold(m_lock);
	const auto unit = [](double lat, double lon) {
		return std::array<double, 3>{ std::cos(lat) * std::cos(lon), std::sin(lat), std::cos(lat) * std::sin(lon) };
	};
	const std::array<double, 3> a = unit(fromLatitude, fromLongitude), b = unit(toLatitude, toLongitude);
	const double angle = std::acos(std::clamp(a[0] * b[0] + a[1] * b[1] + a[2] * b[2], -1.0, 1.0));
	const double radius = code.size / (2 * M_PI), length = angle * radius;
	const int n = std::clamp(samples, 2, 1024);
	// each column as wide as a step: the land's lie along the line, not what's between the steps
	const int64_t width = std::max<int64_t>(1, (int64_t)(length / (n - 1)));
	const std::shared_ptr<const World> shown = world(code, "");
	std::vector<std::pair<std::string, std::shared_ptr<const World>>> without;
	for (const std::string &name : partNames())
		if (std::shared_ptr<const World> w = world(code, name))
			without.emplace_back(name, std::move(w));
	Json::Value out;
	out["length"] = length;
	Json::Value heights(Json::arrayValue), water(Json::arrayValue), parts(Json::objectValue);
	for (const auto &[name, w] : without)
		parts[name] = Json::Value(Json::arrayValue);
	for (int i = 0; i < n; i++) {
		// along the great circle (slerp), as the line on screen runs over the ground
		const double t = (double)i / (n - 1), s = std::sin(angle);
		const double ka = s > 1e-9 ? std::sin((1 - t) * angle) / s : 1 - t, kb = s > 1e-9 ? std::sin(t * angle) / s : t;
		const double x = a[0] * ka + b[0] * kb, y = a[1] * ka + b[1] * kb, z = a[2] * ka + b[2] * kb;
		const double scale = 1 << 20;
		const Place place = placeOf((int64_t)(x * scale), (int64_t)(y * scale), (int64_t)(z * scale));
		const World::Coarse coarse(*shown, width, false);
		const Ground g = shown->ground(place, shown->sunlight(place, std::nullopt));
		const double h = heightOf(g);
		heights.append(h);
		water.append(g.kind == Water::None ? Json::Value() : Json::Value(g.water));
		for (const auto &[name, w] : without) {
			const World::Coarse also(*w, width, false);
			parts[name].append(h - heightOf(w->ground(place, w->sunlight(place, std::nullopt))));
		}
	}
	out["heights"] = heights;
	out["water"] = water;
	out["parts"] = parts;
	return out;
}

std::shared_ptr<const World> Readout::world(const WorldCode &code, const std::string &off)
{
	// (a new world shown: the last one's worlds let go)
	if (code.key() != m_for) {
		m_worlds.clear();
		m_for = code.key();
	}
	if (const auto found = m_worlds.find(off); found != m_worlds.end())
		return found->second;
	WorldCode variant = code;
	if (!off.empty()) {
		auto tuning = std::make_shared<tuning::Tuning>(*code.tuning);
		const std::string knob = "parts." + off;
		const auto *k = std::find_if(std::begin(tuning::KNOBS), std::end(tuning::KNOBS), [&](const auto &k) { return knob == k.name; });
		if (k->read(*tuning) == 0)
			return nullptr; // off already
		k->write(*tuning) = 0;
		variant.tuning = tuning;
	}
	return m_worlds[off] = std::make_shared<const World>(variant);
}

namespace {

Place placeAt(double latitude, double longitude)
{
	const double scale = 1 << 20;
	return placeOf((int64_t)(std::cos(latitude) * std::cos(longitude) * scale), (int64_t)(std::sin(latitude) * scale),
			(int64_t)(std::cos(latitude) * std::sin(longitude) * scale));
}

double heightOf(const Ground &g)
{
	return g.fine() / 16.0 - 0.5; // (a block's face stands at its sixteenth 8)
}

std::vector<std::string> partNames()
{
	std::vector<std::string> out;
	for (const auto &k : tuning::KNOBS) {
		const std::string name = k.name;
		if (name.rfind("parts.", 0) == 0)
			out.push_back(name.substr(6));
	}
	return out;
}

} // namespace

} // namespace lab
