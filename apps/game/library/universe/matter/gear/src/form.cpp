// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/gear/gear.h"
#include "library/universe/matter/gear/errors.gen.h"
#include "library/platform/error/error.h"
#include <json/json.h>
#include <algorithm>

namespace gear {

namespace {

// Each kind of harm, by the name forms.json gives it
constexpr std::pair<const char *, float Harm::*> KINDS[] = {
	{ "cut", &Harm::cut }, { "pierce", &Harm::pierce }, { "blunt", &Harm::blunt },
};

float volume(const Json::Value &v, const char *field, const std::string &form);
Harm harmOf(const Json::Value &v, const std::string &form);

} // namespace

Form Materials::form(const std::string &id, const Json::Value &v) const
{
	Form f{ .id = id, .head = volume(v, "head", id), .haft = v["haft"].isNumeric() && v["haft"].asFloat() == 0 ? 0 : volume(v, "haft", id), .harm = harmOf(v["harm"], id) };
	if (!v["takes"].isArray() || v["takes"].empty())
		err::fail(errors::BadForm, { .detail = id + ": takes is what it can be made of: groups, or materials" });
	for (const Json::Value &t : v["takes"]) {
		const std::string name = t.asString();
		if (std::find(GROUPS.begin(), GROUPS.end(), name) == GROUPS.end() && !find(name))
			err::fail(errors::BadForm, { .detail = id + ": it takes \"" + name + "\", which is neither a group nor a material" });
		f.takes.push_back(name);
	}
	if (!takes(f, steel()))
		err::fail(errors::BadForm, { .detail = id + ": it's measured against itself in steel, so it takes steel" });
	return f;
}

bool takes(const Form &form, const Material &material)
{
	return std::any_of(form.takes.begin(), form.takes.end(), [&](const std::string &t) {
		return t == material.id || t == GROUPS[(size_t)material.group];
	});
}

namespace {

float volume(const Json::Value &v, const char *field, const std::string &form)
{
	if (!v[field].isNumeric() || !(v[field].asFloat() > 0))
		err::fail(errors::BadForm, { .detail = form + ": " + field + " is its size, in cm³" });
	return v[field].asFloat();
}

Harm harmOf(const Json::Value &v, const std::string &form)
{
	Harm out;
	if (!v.isObject())
		err::fail(errors::BadForm, { .detail = form + ": harm is { cut, pierce, blunt }" });
	for (const std::string &name : v.getMemberNames()) {
		const auto *kind = std::find_if(std::begin(KINDS), std::end(KINDS), [&](const auto &k) { return name == k.first; });
		if (kind == std::end(KINDS) || !v[name].isNumeric() || v[name].asFloat() < 0)
			err::fail(errors::BadForm, { .detail = form + ": harm is { cut, pierce, blunt }, each 0 or more (not \"" + name + "\")" });
		out.*(kind->second) = v[name].asFloat();
	}
	return out;
}

} // namespace

} // namespace gear
