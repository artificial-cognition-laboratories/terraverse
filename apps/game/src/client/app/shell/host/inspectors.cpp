// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/host/inspectors.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/client/app/shell/bridge/bridge.h"
#include "src/engine/platform/base/exceptions.h"
#include "library/platform/trace/trace.h"

namespace shell {

void Inspectors::add(const std::string &name, Inspector inspector)
{
	const u32 zone = trace::intern("Inspect: " + name);
	if (!m_inspectors.emplace(name, Kept{ std::move(inspector), zone }).second)
		throw BaseException("inspectors: '" + name + "' is already inspected");
}

void Inspectors::remove(const std::string &name)
{
	m_inspectors.erase(name);
}

Json::Value Inspectors::describe(const std::string &tab) const
{
	Json::Value out(Json::objectValue);
	for (const auto &[name, kept] : m_inspectors) {
		if (kept.inspector.tab != tab)
			continue;
		trace::Zone zone(kept.zone);
		out[name] = kept.inspector.describe();
		out[name]["tab"] = tab;
	}
	return out;
}

void Inspectors::act(const Json::Value &intent)
{
	if (!intent["name"].isString() || !intent["control"].isString())
		err::fail(shell::errors::BadIntent, { .detail = "inspect.act needs strings 'name' and 'control'" });
	const auto it = m_inspectors.find(intent["name"].asString());
	if (it == m_inspectors.end())
		err::fail(shell::errors::BadIntent, { .detail = "nothing called '" + intent["name"].asString() + "' is being inspected" });
	if (const std::optional<std::string> refused = it->second.inspector.act(intent["control"].asString(), intent["value"]))
		err::fail(shell::errors::InspectorRefused, { .detail = *refused });
}

} // namespace shell
