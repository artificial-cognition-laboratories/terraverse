// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <stdexcept>

namespace shell {

// An intent's expected "no": the page shows its reason to the player. Anything
// else a verb throws is an engine bug. (Apart from bridge.h, so what answers an
// intent needn't see Chromium.)
struct Refused : std::runtime_error
{
	using std::runtime_error::runtime_error;
};

} // namespace shell
