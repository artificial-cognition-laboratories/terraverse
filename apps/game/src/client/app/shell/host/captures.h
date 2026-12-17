// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <json/json.h>

// What the debugger's page asks for over a range, read from the recorder: safe off the main thread (each read
// takes the recorder's own locks), so they're answered on the bridge's worker.
namespace shell::captures {

// Every thread's zones in [from, to] (ns), whole.
Json::Value zones(u64 from, u64 to);
// The client's messages in [from, to] (ns).
Json::Value messages(u64 from, u64 to);
// The message types' names, by number, each way.
Json::Value messageNames();

} // namespace shell::captures
