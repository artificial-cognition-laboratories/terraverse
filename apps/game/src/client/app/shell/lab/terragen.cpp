// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/terragen.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/client/views/scenes/kinds/planetarium.h"
#include <json/json.h>

namespace lab {

namespace {

std::string stringField(const Json::Value &intent, const char *field);

} // namespace

Terragen::Terragen(Opts opts) :
	m_opts(std::move(opts)),
	m_knobs(Knobs<TerragenTable>::boot({ /* file */ m_opts.file })),
	m_intents(m_opts.shell)
{
	m_opts.shell.planetarium().serve([this](const Json::Value &body) {
		if (!body.isObject() || !body["code"].isString())
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.show in the lab needs body { code, tuned }" });
		// (`tuned` only makes a changed tuning another body: what's shown is the knobs' now)
		return m_bodies.make(body["code"].asString(), m_knobs->shown());
	});
	m_intents.on("lab.knobs", [this](const Json::Value &) { return m_knobs->describe(); });
	m_intents.on("lab.set", [this](const Json::Value &intent) {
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
	m_opts.shell.planetarium().serve(nullptr); // its bodies were this lab's
}

void Terragen::draw(const Frame &frame)
{
	shell::Planetarium &planet = m_opts.shell.planetarium();
	planet.pointer(frame.pointer);
	planet.tick(frame.dtime); // a body made on the worker goes on screen here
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

} // namespace

} // namespace lab
