// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/effects/src/def.h"
#include <string>
#include <vector>

namespace Json { class Value; }

/*
	Effects from JSON, and back (the seam: each field checked here once). A field it doesn't know, a value of the
	wrong kind or out of range, fails with effects::errors::BadDef naming where. Colours are "#rrggbb" (sRGB, made
	linear here); angles are degrees. What's left out takes def.h's default, and writing leaves out what's default.
*/
namespace effects::read {

EffectDef effect(const Json::Value &v, const std::string &where);
// A file's text: { "effects": [ ... ] }, each named once
std::vector<EffectDef> file(const std::string &text, const std::string &where);

Json::Value json(const EffectDef &def);
std::string file(const std::vector<EffectDef> &defs);
// One effect as a person reads it: its fields in the order def.h gives them, a list on one line, numbers short
std::string text(const EffectDef &def);

} // namespace effects::read
