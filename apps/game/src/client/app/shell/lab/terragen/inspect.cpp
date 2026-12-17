// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/terragen/inspect.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/client/views/scenes/kinds/planetarium.h"
#include <cmath>

namespace lab {

namespace {

// a place from the page ({ latitude, longitude }, radians), checked here where it arrives
std::pair<double, double> placeOf(const Json::Value &place, const char *what);
// how far over the land a profile's line is drawn (blocks, before the land's lift)
constexpr double LINE_OVER = 3;

} // namespace

Inspect::Inspect(Opts opts) : m_opts(opts), m_intents(m_opts.shell)
{
	m_intents.on("lab.pick", [this](const Json::Value &intent) {
		// (the mouse over the planet is the engine's, not the page's: where it is now, unless the page says)
		const bool given = intent["x"].isNumeric() && intent["y"].isNumeric();
		const float k = m_opts.shell.scale();
		const auto pick = m_opts.shell.planetarium().pick(given ? intent["x"].asDouble() : m_pointer.X / k,
				given ? intent["y"].asDouble() : m_pointer.Y / k);
		if (!pick)
			return Json::Value();
		Json::Value out;
		out["latitude"] = pick->latitude;
		out["longitude"] = pick->longitude;
		return out;
	});
	m_intents.onAsync("lab.read", [this](const Json::Value &intent) { return read(intent); });
	m_intents.onAsync("lab.profile", [this](const Json::Value &intent) { return profile(intent); });
	m_intents.onAsync("lab.stages", [this](const Json::Value &) { return m_stages.names(code()); });
	m_intents.onAsync("lab.stage", [this](const Json::Value &intent) {
		if (!intent["index"].isInt() || !intent["width"].isInt())
			err::fail(shell::errors::BadIntent, { .detail = "lab.stage takes { index, width }" });
		return m_stages.map(code(), intent["index"].asInt(), intent["width"].asInt());
	});
	m_intents.on("lab.unline", [this](const Json::Value &) {
		std::lock_guard hold(m_lock);
		m_line = std::optional<planetarium::Planetarium::Path>();
		return Json::Value();
	});
}

void Inspect::shown(const std::string &code, std::shared_ptr<const terragen::tuning::Tuning> tuning)
{
	std::lock_guard hold(m_lock);
	m_code = code;
	m_tuning = std::move(tuning);
}

void Inspect::frame(v2s32 pointer)
{
	m_pointer = pointer;
	std::optional<std::optional<planetarium::Planetarium::Path>> line;
	{
		std::lock_guard hold(m_lock);
		line.swap(m_line);
	}
	if (line)
		m_opts.shell.planetarium().path(std::move(*line));
}

terragen::WorldCode Inspect::code()
{
	std::lock_guard hold(m_lock);
	if (m_code.empty())
		err::fail(shell::errors::BadIntent, { .detail = "the lab shows no world yet" });
	return terragen::WorldCode::decode(m_code, m_tuning);
}

Json::Value Inspect::read(const Json::Value &intent)
{
	const auto [latitude, longitude] = placeOf(intent, "lab.read");
	return m_readout.at(code(), latitude, longitude);
}

Json::Value Inspect::profile(const Json::Value &intent)
{
	const auto [fromLat, fromLon] = placeOf(intent["from"], "lab.profile's from");
	const auto [toLat, toLon] = placeOf(intent["to"], "lab.profile's to");
	if (!intent["samples"].isInt())
		err::fail(shell::errors::BadIntent, { .detail = "lab.profile takes { from, to, samples }" });
	const terragen::WorldCode world = code();
	Json::Value out = m_readout.profile(world, fromLat, fromLon, toLat, toLon, intent["samples"].asInt());
	// its line over the land, as tall as the land's drawn, from the body's centre (the planet's path)
	planetarium::Planetarium::Path path{ planet::Atlas::HOME, {} };
	const Json::Value &heights = out["heights"];
	const double radius = world.size / (2 * M_PI);
	const auto unit = [](double lat, double lon) {
		return std::array<double, 3>{ std::cos(lat) * std::cos(lon), std::sin(lat), std::cos(lat) * std::sin(lon) };
	};
	const std::array<double, 3> a = unit(fromLat, fromLon), b = unit(toLat, toLon);
	const double angle = std::acos(std::clamp(a[0] * b[0] + a[1] * b[1] + a[2] * b[2], -1.0, 1.0)), s = std::sin(angle);
	std::lock_guard hold(m_lock);
	for (Json::ArrayIndex i = 0; i < heights.size(); i++) {
		const double t = heights.size() > 1 ? (double)i / (heights.size() - 1) : 0;
		const double ka = s > 1e-9 ? std::sin((1 - t) * angle) / s : 1 - t, kb = s > 1e-9 ? std::sin(t * angle) / s : t;
		const double r = radius + (std::max(0.0, heights[i].asDouble()) + LINE_OVER) * m_lift;
		path.points.push_back({ (a[0] * ka + b[0] * kb) * r, (a[1] * ka + b[1] * kb) * r, (a[2] * ka + b[2] * kb) * r });
	}
	m_line = std::move(path);
	return out;
}

namespace {

std::pair<double, double> placeOf(const Json::Value &place, const char *what)
{
	if (!place.isObject() || !place["latitude"].isNumeric() || !place["longitude"].isNumeric())
		err::fail(shell::errors::BadIntent, { .detail = std::string(what) + " takes { latitude, longitude }: radians" });
	return { place["latitude"].asDouble(), place["longitude"].asDouble() };
}

} // namespace

} // namespace lab
