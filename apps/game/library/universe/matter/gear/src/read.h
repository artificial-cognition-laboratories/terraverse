// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/error/error.h"
#include "library/universe/matter/gear/gear.h"
#include <json/json.h>

// What forms.json and armour.json both say, read alike: each fails with the caller's `bad`, naming `what` has it wrong.
namespace gear::read {

// A number over 0; `means`: what it is, said of one that isn't.
float positive(const Json::Value &v, const char *field, const err::Entry &bad, const std::string &what, const char *means);
// { cut, pierce, blunt }, any left out 0.
Harm harm(const Json::Value &v, const err::Entry &bad, const std::string &what, const char *field);
// What it can be made of: groups, or materials' ids.
std::vector<std::string> takes(const Json::Value &v, const Materials &materials, const err::Entry &bad, const std::string &what);
bool taken(const std::vector<std::string> &takes, const Material &material);

} // namespace gear::read
