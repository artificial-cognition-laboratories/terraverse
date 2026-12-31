// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/fit.h"
#include "src/engine/platform/base/exceptions.h"
#include <json/json.h>
#include <memory>

namespace headless {

namespace {

[[noreturn]] void refuse(const std::string &why) { throw BaseException("body: --fit: " + why); }
// Every key of an object must be one of these.
void only(const Json::Value &object, const char *what, std::initializer_list<const char *> keys);
float number(const Json::Value &v, const char *what, float low, float high);

Fit::Eye eyeOf(const Json::Value &v)
{
	only(v, "eye", { "width", "height", "rate" });
	Fit::Eye eye;
	if (v.isMember("width"))
		eye.width = (unsigned)number(v["width"], "eye.width", 16, 4096);
	if (v.isMember("height"))
		eye.height = (unsigned)number(v["height"], "eye.height", 16, 4096);
	if (v.isMember("rate"))
		eye.rate = number(v["rate"], "eye.rate", 0.1f, 60);
	return eye;
}

std::map<std::string, Fit::Sense> sensesOf(const Json::Value &v)
{
	if (!v.isObject())
		refuse("senses is an object, a sense's name to its rate and noise");
	std::map<std::string, Fit::Sense> out;
	for (const std::string &name : v.getMemberNames()) {
		only(v[name], name.c_str(), { "rate", "noise" });
		Fit::Sense s;
		if (v[name].isMember("rate"))
			s.rate = number(v[name]["rate"], "a sense's rate", 0.01f, 60);
		if (v[name].isMember("noise"))
			s.noise = number(v[name]["noise"], "a sense's noise", 0, 1e6f);
		out[name] = s;
	}
	return out;
}

} // namespace

Fit Fit::read(const std::string &json)
{
	Json::Value v;
	std::string why;
	const std::unique_ptr<Json::CharReader> reader(Json::CharReaderBuilder().newCharReader());
	if (!reader->parse(json.data(), json.data() + json.size(), &v, &why))
		refuse("not JSON: " + why);
	only(v, "a fit", { "eye", "senses", "muscles", "skills", "reflexes", "memory", "knows", "truth" });
	Fit fit;
	if (v.isMember("eye") && !v["eye"].isNull())
		fit.eye = eyeOf(v["eye"]);
	if (v.isMember("senses"))
		fit.senses = sensesOf(v["senses"]);
	for (const auto &[key, into] : { std::pair("muscles", &fit.muscles), std::pair("memory", &fit.memory), std::pair("truth", &fit.truth) })
		if (v.isMember(key)) {
			if (!v[key].isBool())
				refuse(std::string(key) + " is true or false");
			*into = v[key].asBool();
		}
	for (const auto &[key, into] : { std::pair("skills", &fit.skills), std::pair("reflexes", &fit.reflexes) })
		if (v.isMember(key)) {
			if (!v[key].isArray())
				refuse(std::string(key) + " is a list of names");
			into->emplace();
			for (const Json::Value &name : v[key]) {
				if (!name.isString())
					refuse(std::string(key) + " is a list of names");
				(*into)->insert(name.asString());
			}
		}
	if (v.isMember("knows")) {
		if (v["knows"] != "seen" && v["knows"] != "loaded")
			refuse("knows is \"seen\" or \"loaded\"");
		fit.knows = v["knows"] == "seen" ? Knows::Seen : Knows::Loaded;
	}
	return fit;
}

namespace {

void only(const Json::Value &object, const char *what, std::initializer_list<const char *> keys)
{
	if (!object.isObject())
		refuse(std::string(what) + " is an object");
	for (const std::string &key : object.getMemberNames()) {
		bool known = false;
		for (const char *k : keys)
			known |= key == k;
		if (!known)
			refuse(std::string(what) + " has no " + key);
	}
}

float number(const Json::Value &v, const char *what, float low, float high)
{
	if (!v.isNumeric() || v.asFloat() < low || v.asFloat() > high)
		refuse(std::string(what) + " is a number, " + std::to_string(low) + " to " + std::to_string(high));
	return v.asFloat();
}

} // namespace

} // namespace headless
