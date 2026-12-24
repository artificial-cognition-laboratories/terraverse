// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/runtime/mods/sidecar/content.h"

namespace sidecar::content {

// The grid's recipes, the firings and the fuels as the sidecar sends them (ops.ts: content), into `content`.
void recipesOf(const mp::Value &p, Content &content);
// Them as the content's fingerprint has them.
std::string recipesPrinted(const Content &content);

} // namespace sidecar::content
