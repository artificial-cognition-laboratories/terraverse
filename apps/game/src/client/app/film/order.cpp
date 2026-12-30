// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/film/order.h"
#include "src/engine/platform/base/exceptions.h"

namespace film {

namespace {

[[noreturn]] void wrong(const std::string &what)
{
	throw SerializationError("TOCLIENT_UI camera: " + what);
}

float number(const Json::Value &v, const char *name, float otherwise)
{
	if (!v.isMember(name))
		return otherwise;
	if (!v[name].isNumeric())
		wrong(std::string(name) + " isn't a number");
	return v[name].asFloat();
}

std::string text(const Json::Value &v, const char *name)
{
	if (!v[name].isString())
		wrong(std::string(name) + " isn't text");
	return v[name].asString();
}

v3f place(const Json::Value &v)
{
	if (!v.isArray() || v.size() != 3 || !v[0].isNumeric() || !v[1].isNumeric() || !v[2].isNumeric())
		wrong("a place isn't [x, y, z]");
	return v3f(v[0].asFloat(), v[1].asFloat(), v[2].asFloat());
}

std::vector<v3f> places(const Json::Value &v)
{
	if (!v.isArray() || v.empty())
		wrong("a path has no places");
	std::vector<v3f> out;
	for (const Json::Value &p : v)
		out.push_back(place(p));
	return out;
}

std::optional<camera::Span> span(const Json::Value &v)
{
	if (v.isNull())
		return std::nullopt;
	if (!v.isArray() || v.size() != 2 || !v[0].isNumeric() || !v[1].isNumeric())
		wrong("a span isn't [from, to]");
	return camera::Span{ v[0].asFloat(), v[1].asFloat() };
}

camera::Ease ease(const std::string &name)
{
	static constexpr std::pair<const char *, camera::Ease> NAMES[] = {
		{ "linear", camera::Ease::Linear }, { "in", camera::Ease::In }, { "out", camera::Ease::Out }, { "inOut", camera::Ease::InOut },
	};
	for (const auto &[known, value] : NAMES)
		if (name == known)
			return value;
	wrong("no ease " + name);
}

Over over(const Json::Value &v, size_t n)
{
	Over o;
	o.key = std::to_string(n);
	o.piece = text(v, "piece");
	o.props = v["props"];
	o.at = number(v, "at", 0);
	o.cue = v["cue"].isString() ? v["cue"].asString() : "";
	o.seconds = number(v, "for", 0);
	if (!v["pin"].isNull()) {
		o.pinned = true;
		o.pin_body = (u16)number(v["pin"], "body", 0);
		o.pin = place(v["pin"]["at"]);
	}
	return o;
}

Take take(const Json::Value &v)
{
	Take t;
	t.out = text(v, "out");
	if (!v["size"].isArray() || v["size"].size() != 2 || !v["size"][0].isUInt() || !v["size"][1].isUInt())
		wrong("a take's size isn't [width, height]");
	t.width = v["size"][0].asUInt();
	t.height = v["size"][1].asUInt();
	t.fps = number(v, "fps", 60);
	t.sub = (u32)number(v, "sub", 1);
	t.shutter = number(v, "shutter", 0.5f);
	t.graphics = v.get("graphics", true).asBool();
	if (!(t.fps > 0) || t.sub < 1)
		wrong("a take has some frames a second, and a picture or more a frame");
	for (const Json::Value &f : v["only"])
		t.only.push_back(f.asUInt());
	return t;
}

} // namespace

Order readOrder(const Json::Value &v)
{
	if (!v.isObject() || !v["track"].isObject())
		wrong("it has no track");
	const Json::Value &t = v["track"];
	Order o;
	o.id = text(v, "id");
	o.track.seconds = number(t, "seconds", 0);
	o.track.places = places(t["places"]);
	o.track.looks = places(t["looks"]);
	o.track.ease = ease(text(t, "ease"));
	o.track.lens = span(t["lens"]).value_or(o.track.lens);
	o.track.roll = span(t["roll"]).value_or(o.track.roll);
	o.track.shake = number(t, "shake", 0);
	o.track.seed = (u32)number(t, "seed", 1);
	o.places_body = (u16)number(t, "placesBody", 0);
	o.looks_body = (u16)number(t, "looksBody", 0);
	o.lag = number(t, "lag", 0);
	o.aperture = number(t, "aperture", 0);
	o.focus = number(t, "focus", 0);
	if (const Json::Value &d = v["days"]; d.isArray() && d.size() == 2 && d[0].isNumeric() && d[1].isNumeric())
		o.days = { d[0].asDouble(), d[1].asDouble() };
	else if (!d.isNull())
		wrong("its days aren't [from, to]");
	for (const Json::Value &one : v["over"])
		o.over.push_back(over(one, o.over.size()));
	if (!v["take"].isNull())
		o.take = take(v["take"]);
	return o;
}

} // namespace film
