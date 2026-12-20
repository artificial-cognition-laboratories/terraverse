// What TypeScript mods declare while they load (sprint 119): their blocks, their items and
// the media both draw from, as the sidecar sends it once, read here into a strict shape.
#pragma once

#include "src/engine/build/define/content/declared.h"
#include <string>

namespace sidecar {

namespace mp { class Value; }

// The engine's, as the sidecar reads it.
using Content = engine::Content;

namespace content {

// The sidecar's content payload, protocol checked. Throws Error saying what isn't right.
Content read(const mp::Value &payload);

// What a restarted sidecar's content must match: its declarations, in order.
std::string fingerprint(const Content &content);

} // namespace content

} // namespace sidecar
