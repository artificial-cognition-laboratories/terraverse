// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/runtime/mods/sidecar/content.h"

namespace sidecar::content {

// A block as the sidecar sends it (ops.ts: content), checked: throws Error naming it and what's wrong.
Content::Block blockOf(const mp::Value &b);
// A block's or an item's tags (sprint 201): its `tags`, each a word.
std::vector<std::string> tagsOf(const mp::Value &thing);

} // namespace sidecar::content
