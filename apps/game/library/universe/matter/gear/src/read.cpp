// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/gear/src/read.h"
#include <algorithm>

namespace gear::read {

namespace {
// Each kind of harm, by the name the tables give it
constexpr std::pair<const char *, float Harm::*> KINDS[] = {
	{ "cut", &Harm::cut }, { "pierce", &Harm::pierce }, { "blunt", &Harm::blunt },
};
} // namespace

float positive(const Json::Value &v, const char *field, const err::Entry &bad, const std::string &what, const char *means)
{
	if (!v[field].isNumeric() || !(v[field].asFloat() > 0))
		err::fail(bad, { .detail = what + ": " + field + " is " + means });
	return v[field].asFloat();
}

Harm harm(const Json::Value &v, const err::Entry &bad, const std::string &what, const char *field)
{
	Harm out;
	if (!v.isObject())
		err::fail(bad, { .detail = what + ": " + field + " is { cut, pierce, blunt }" });
	for (const std::string &name : v.getMemberNames()) {
		const auto *kind = std::find_if(std::begin(KINDS), std::end(KINDS), [&](const auto &k) { return name == k.first; });
		if (kind == std::end(KINDS) || !v[name].isNumeric() || v[name].asFloat() < 0)
			err::fail(bad, { .detail = what + ": " + field + " is { cut, pierce, blunt }, each 0 or more (not \"" + name + "\")" });
		out.*(kind->second) = v[name].asFloat();
	}
	return out;
}

std::vector<std::string> takes(const Json::Value &v, const Materials &materials, const err::Entry &bad, const std::string &what)
{
	if (!v.isArray() || v.empty())
		err::fail(bad, { .detail = what + ": takes is what it can be made of: groups, or materials" });
	std::vector<std::string> out;
	for (const Json::Value &t : v) {
		const std::string name = t.asString();
		if (std::find(GROUPS.begin(), GROUPS.end(), name) == GROUPS.end() && !materials.find(name))
			err::fail(bad, { .detail = what + ": it takes \"" + name + "\", which is neither a group nor a material" });
		out.push_back(name);
	}
	return out;
}

bool taken(const std::vector<std::string> &takes, const Material &material)
{
	return std::any_of(takes.begin(), takes.end(), [&](const std::string &t) {
		return t == material.id || t == GROUPS[(size_t)material.group];
	});
}

} // namespace gear::read
