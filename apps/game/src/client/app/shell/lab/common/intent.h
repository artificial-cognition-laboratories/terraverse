// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <cstdint>
#include <functional>
#include <string>

/*
	What a lab's verbs read from the page (the seam: each field checked here
	once), and how a move's expected no reaches it: a bad value, the page's or
	a file's, refused with its reason while the lab carries on.
*/
namespace lab::intent {

// Each throws std::invalid_argument naming the field for one that's missing or the wrong kind.
std::string text(const Json::Value &intent, const char *field);
double number(const Json::Value &intent, const char *field);
uint32_t whole(const Json::Value &intent, const char *field);

// The move's answer, or shell::refused with the reason for an invalid_argument or runtime_error.
Json::Value refusing(const std::function<Json::Value()> &move);

} // namespace lab::intent
