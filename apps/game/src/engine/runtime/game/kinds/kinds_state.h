// Terraverse: what the native entity kinds share (kinds.cpp, dropped.cpp): how they read and
// write what's saved of them, and the world's pull.
#pragma once

#include <json/json.h>
#include <string>

class ServerEnvironment;

namespace kinds {

// The world's gravity, BS per second squared (movement_gravity, WorldSettings::Bodies).
float gravity(ServerEnvironment &env);
// What was saved, as JSON; null if it isn't.
Json::Value parse(const std::string &state);
// Saved, as one line of JSON.
std::string write(const Json::Value &v);
// What a world saved before (Lua's serialize: return { ["key"] = "value", … }): the text
// of one string field, or "" if it's not there.
std::string luaField(const std::string &state, const std::string &key);

} // namespace kinds
