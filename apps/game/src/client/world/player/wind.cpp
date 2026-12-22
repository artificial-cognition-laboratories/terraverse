// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/wind.h"
#include <json/json.h>
#include <memory>
#include <stdexcept>

namespace weatherheard {

std::optional<v2f> wind(const std::string &json)
{
	Json::Value v;
	std::string why;
	const std::unique_ptr<Json::CharReader> reader(Json::CharReaderBuilder().newCharReader());
	if (!reader->parse(json.data(), json.data() + json.size(), &v, &why))
		throw std::invalid_argument("the weather isn't JSON: " + why);
	if (v.isNull())
		return std::nullopt;
	const Json::Value &w = v["wind"];
	if (!w.isObject() || !w["x"].isNumeric() || !w["z"].isNumeric())
		throw std::invalid_argument("the weather has no wind { x, z }");
	return v2f(w["x"].asFloat(), w["z"].asFloat());
}

} // namespace weatherheard
