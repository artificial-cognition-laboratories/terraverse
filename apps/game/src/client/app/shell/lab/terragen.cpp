// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/terragen.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/client/views/scenes/kinds/planetarium.h"
#include <json/json.h>
#include <algorithm>
#include <iterator>

namespace lab {

namespace {

std::string stringField(const Json::Value &intent, const char *field);
// The page's way of looking (lab.look), checked here where it arrives
planetarium::Look lookOf(const Json::Value &intent);
// A tuning with the land's parts the page asked for off (`parts`: { name: on }, the tuning's parts.* knobs: none,
// all on); the shown tuning itself when none is
std::shared_ptr<const terragen::tuning::Tuning> withParts(std::shared_ptr<const terragen::tuning::Tuning> tuning,
		const Json::Value &parts);

} // namespace

Terragen::Terragen(Opts opts) :
	m_opts(std::move(opts)),
	m_knobs(Knobs<TerragenTable>::boot({ /* file */ m_opts.file })),
	m_inspect({ .shell = m_opts.shell }),
	m_intents(m_opts.shell)
{
	m_opts.shell.planetarium().serve([this](const Json::Value &body) {
		if (!body.isObject() || !body["code"].isString())
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.show in the lab needs body { code, tuned, parts? }" });
		// (`tuned` only makes a changed tuning another body: what's shown is the knobs' now; the parts are the view's,
		// never the knobs': off only in what's shown, never saved)
		const auto tuning = withParts(m_knobs->shown(), body["parts"]);
		m_inspect.shown(body["code"].asString(), tuning);
		return m_bodies.make(body["code"].asString(), tuning);
	});
	m_intents.on("lab.look", [this](const Json::Value &intent) {
		const planetarium::Look look = lookOf(intent);
		m_inspect.lift(look.on ? look.lift : 1);
		m_opts.shell.planetarium().look(look);
		return Json::Value();
	});
	// the camera where it is, and put back (the page's saved views)
	m_intents.on("lab.camera", [this](const Json::Value &) {
		const auto placed = m_opts.shell.planetarium().camera();
		if (!placed)
			return Json::Value();
		Json::Value out;
		out["latitude"] = placed->latitude;
		out["longitude"] = placed->longitude;
		out["altitude"] = placed->altitude;
		out["heading"] = placed->heading;
		out["tilt"] = placed->tilt;
		return out;
	});
	m_intents.on("lab.goto", [this](const Json::Value &intent) {
		for (const char *field : { "latitude", "longitude", "altitude", "heading", "tilt" })
			if (!intent[field].isNumeric())
				err::fail(shell::errors::BadIntent, { .detail = "lab.goto takes { latitude, longitude, altitude, heading, tilt }" });
		m_opts.shell.planetarium().camera({ intent["latitude"].asDouble(), intent["longitude"].asDouble(),
				intent["altitude"].asDouble(), intent["heading"].asDouble(), intent["tilt"].asDouble() }, 0.8);
		return Json::Value();
	});
	m_intents.on("lab.knobs", [this](const Json::Value &) { return m_knobs->describe(); });
	m_intents.on("lab.set", [this](const Json::Value &intent) {
		// (the land's parts are the view's, sent with the body asked for: never a knob edited, never saved)
		if (stringField(intent, "name").rfind("parts.", 0) == 0)
			err::fail(shell::errors::BadIntent, { .detail = "the land's parts are turned on and off with the body shown, not set" });
		Json::Value out;
		out["tier"] = m_knobs->set(stringField(intent, "name"), stringField(intent, "value"));
		out["knobs"] = m_knobs->describe();
		return out;
	});
	m_intents.on("lab.reset", [this](const Json::Value &intent) {
		m_knobs->reset(intent["name"].isString() ? std::optional(intent["name"].asString()) : std::nullopt);
		return m_knobs->describe();
	});
	m_intents.on("lab.flip", [this](const Json::Value &intent) {
		if (!intent["saved"].isBool())
			err::fail(shell::errors::BadIntent, { .detail = "lab.flip needs { saved }" });
		m_knobs->flip(intent["saved"].asBool());
		return m_knobs->describe();
	});
	m_intents.on("lab.save", [this](const Json::Value &) {
		Json::Value out;
		try {
			out["changed"] = m_knobs->save();
		} catch (const std::runtime_error &e) {
			err::fail(shell::errors::LabNotSaved, { .detail = e.what(), .cause = std::current_exception() });
		}
		out["knobs"] = m_knobs->describe();
		return out;
	});
}

Terragen::~Terragen()
{
	m_opts.shell.planetarium().look({}); // (the window's next host sees the land as it's drawn in game)
	m_opts.shell.planetarium().serve(nullptr); // its bodies were this lab's
}

void Terragen::draw(const Frame &frame)
{
	shell::Planetarium &planet = m_opts.shell.planetarium();
	planet.pointer(frame.pointer);
	planet.tick(frame.dtime); // a body made on the worker goes on screen here
	m_inspect.frame(frame.pointer);
	planet.draw(frame.driver);
}

bool Terragen::mouse(const SEvent &event)
{
	shell::Planetarium &planet = m_opts.shell.planetarium();
	return planet.shown() && planet.handle(event);
}

namespace {

std::string stringField(const Json::Value &intent, const char *field)
{
	if (!intent[field].isString())
		err::fail(shell::errors::BadIntent, { .detail = std::string("missing text field '") + field + "'" });
	return intent[field].asString();
}

std::shared_ptr<const terragen::tuning::Tuning> withParts(std::shared_ptr<const terragen::tuning::Tuning> tuning,
		const Json::Value &parts)
{
	if (parts.isNull())
		return tuning;
	if (!parts.isObject())
		err::fail(shell::errors::BadIntent, { .detail = "the lab's body: 'parts' must be { name: on }" });
	auto out = std::make_shared<terragen::tuning::Tuning>(*tuning);
	for (const std::string &name : parts.getMemberNames()) {
		const std::string knob = "parts." + name;
		const auto *found = std::find_if(std::begin(TerragenTable::KNOBS), std::end(TerragenTable::KNOBS),
				[&](const auto &k) { return knob == k.name; });
		if (found == std::end(TerragenTable::KNOBS) || !parts[name].isBool())
			err::fail(shell::errors::BadIntent, { .detail = "the lab's body: no part '" + name + "' to turn on or off" });
		found->write(*out) = parts[name].asBool() ? 1 : 0;
	}
	return out;
}

planetarium::Look lookOf(const Json::Value &intent)
{
	const auto number = [&](const char *field, double least, double most) {
		if (!intent[field].isNumeric() || intent[field].asDouble() < least || intent[field].asDouble() > most)
			err::fail(shell::errors::BadIntent, { .detail = std::string("lab.look: '") + field + "' must be a number from " +
				std::to_string(least) + " to " + std::to_string(most) });
		return intent[field].asDouble();
	};
	const auto flag = [&](const char *field) {
		if (!intent[field].isBool())
			err::fail(shell::errors::BadIntent, { .detail = std::string("lab.look: '") + field + "' must be true or false" });
		return intent[field].asBool();
	};
	return {
		.on = flag("on"),
		.tilt = number("tilt", 0, planetarium::OrbitCamera::MOST_TILT),
		.azimuth = number("azimuth", -10, 10),
		.elevation = number("elevation", 0, 1.6),
		.lift = number("lift", 1, 10),
		.relief = number("relief", 0, 10),
		.shadows = flag("shadows"),
		.holes = flag("holes"),
		.colour = (planetarium::Look::Colour)(int)number("colour", 0, 3),
		.ramp = number("ramp", 10, 10000),
	};
}

} // namespace

} // namespace lab
