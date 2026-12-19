// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/runtime/mods/sidecar/content.h"

namespace sidecar::content {

// A block as the sidecar sends it (ops.ts: content), checked: throws Error naming it and what's wrong.
Content::Block blockOf(const mp::Value &b);

} // namespace sidecar::content
