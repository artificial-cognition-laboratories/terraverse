// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/platform/base/catch.h"

#include "src/engine/platform/system/log.h"

namespace Catch {
	std::ostream& cout() {
		return rawstream;
	}
	std::ostream& clog() {
		return rawstream;
	}
	std::ostream& cerr() {
		return rawstream;
	}
}
