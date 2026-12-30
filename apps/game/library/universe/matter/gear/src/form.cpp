// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/gear/gear.h"
#include "library/universe/matter/gear/errors.gen.h"
#include "library/universe/matter/gear/src/read.h"
#include "library/platform/error/error.h"
#include <json/json.h>

namespace gear {

Form Materials::form(const std::string &id, const Json::Value &v) const
{
	const auto volume = [&](const char *field) {
		return read::positive(v, field, errors::BadForm, id, "its size, in cm³");
	};
	Form f{ .id = id, .head = volume("head"), .haft = v["haft"].isNumeric() && v["haft"].asFloat() == 0 ? 0 : volume("haft"), .harm = read::harm(v["harm"], errors::BadForm, id, "harm") };
	f.takes = read::takes(v["takes"], *this, errors::BadForm, id);
	if (!takes(f, steel()))
		err::fail(errors::BadForm, { .detail = id + ": it's measured against itself in steel, so it takes steel" });
	return f;
}

bool takes(const Form &form, const Material &material) { return read::taken(form.takes, material); }

} // namespace gear
