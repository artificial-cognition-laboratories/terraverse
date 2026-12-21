// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/sound/src/fields.h"
#include "library/render/sound/src/catalogue.h"

namespace sound::fields {

void only(const Json::Value &v, std::initializer_list<const char *> keys, const std::string &at)
{
	if (!v.isObject())
		throw SoundError(at + ": isn't an object");
	for (const std::string &k : v.getMemberNames()) {
		bool known = false;
		for (const char *key : keys)
			known = known || k == key;
		if (!known)
			throw SoundError(at + ": " + k + " isn't a field it has");
	}
}

const Json::Value &field(const Json::Value &v, const char *key, const std::string &at)
{
	if (!v.isMember(key))
		throw SoundError(at + ": no " + key);
	return v[key];
}

std::string text(const Json::Value &v, const char *key, const std::string &at)
{
	const Json::Value &f = field(v, key, at);
	if (!f.isString() || f.asString().empty())
		throw SoundError(at + ": " + key + " isn't a name");
	return f.asString();
}

float number(const Json::Value &v, const char *key, const std::string &at)
{
	const Json::Value &f = field(v, key, at);
	if (!f.isNumeric())
		throw SoundError(at + ": " + key + " isn't a number");
	return f.asFloat();
}

float within(const Json::Value &v, const char *key, float lo, float hi, const std::string &at)
{
	const float f = number(v, key, at);
	if (!(f >= lo && f <= hi))
		throw SoundError(at + ": " + key + " is " + std::to_string(f) + ", outside " + std::to_string(lo) + " to " +
				std::to_string(hi));
	return f;
}

std::optional<float> fact(const Json::Value &v, const char *key, const std::string &at)
{
	if (!v.isMember(key))
		return std::nullopt;
	const float f = number(v, key, at);
	if (!(f > 0))
		throw SoundError(at + ": " + key + " must be above 0");
	return f;
}

} // namespace sound::fields
