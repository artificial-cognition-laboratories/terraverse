// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/arms/src/kinds.h"

namespace Json { class Value; }

namespace arms {

// A gun as the server told it (the UI value "arms", its `guns` by item): what a client works out its aim, bloom and kick by.
Gun gunOf(const Json::Value &told);

} // namespace arms
