// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <initializer_list>
#include <optional>
#include <string>

/*
	Reading the store's files (sound.json, beds.json): each field checked once, at the seam, and named by where it
	was when it's wrong. Each throws SoundError.
*/
namespace sound::fields {

// An object with no field but these.
void only(const Json::Value &v, std::initializer_list<const char *> keys, const std::string &at);
const Json::Value &field(const Json::Value &v, const char *key, const std::string &at);
// A name: a string, not empty.
std::string text(const Json::Value &v, const char *key, const std::string &at);
float number(const Json::Value &v, const char *key, const std::string &at);
// A number within [lo, hi].
float within(const Json::Value &v, const char *key, float lo, float hi, const std::string &at);
// A fact, above 0, or none when it isn't there.
std::optional<float> fact(const Json::Value &v, const char *key, const std::string &at);

} // namespace sound::fields
