// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/bridge/joins.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/client/app/shell/bridge/bridge.h"
#include "src/client/app/shell/host/shell.h"
#include <stdexcept>
#include <utility>

namespace shell {

namespace {
	std::string field(const Json::Value &intent, const char *name);
}

Joins::Joins(Opts opts)
{
	if (opts.first) {
		if (auto *someone = std::get_if<Friend>(&*opts.first))
			m_pending = std::move(*someone);
		else
			m_server = std::get<Server>(std::move(*opts.first));
	}
	opts.intents.on("join.later", [this](const Json::Value &intent) {
		m_pending = Friend{ field(intent, "id"), field(intent, "name") };
		return Json::Value();
	});
	// taken once: a menu shown again later doesn't join again
	opts.intents.on("join.pending", [this](const Json::Value &) {
		if (!m_pending)
			return Json::Value();
		Json::Value out;
		out["id"] = m_pending->id;
		out["name"] = m_pending->name;
		m_pending.reset();
		return out;
	});
}

std::optional<Joins::Server> Joins::server()
{
	return std::exchange(m_server, std::nullopt);
}

Joins::Asked Joins::parse(const std::string &arg)
{
	if (arg.starts_with("terra://"))
		return Server{ arg };
	const size_t colon = arg.find(':');
	if (colon == std::string::npos || colon == 0 || colon + 1 == arg.size())
		throw std::invalid_argument("--join takes <account id>:<handle>, not \"" + arg + "\"");
	return Friend{ arg.substr(0, colon), arg.substr(colon + 1) };
}

namespace {

std::string field(const Json::Value &intent, const char *name)
{
	if (!intent[name].isString() || intent[name].asString().empty())
		err::fail(shell::errors::BadIntent, { .detail = std::string("join.later needs a string '") + name + "'" });
	return intent[name].asString();
}

} // namespace

} // namespace shell
