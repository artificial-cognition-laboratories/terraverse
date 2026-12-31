// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/host/ui.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/client/app/shell/bridge/bridge.h"
#include "src/client/app/shell/host/shell.h"
#include "src/client/world/session/client.h"

namespace shell {

void Ui::update()
{
	for (const auto &[key, value] : values.take(*m_opts.client))
		post(key, value);
}

void Ui::replay()
{
	for (const auto &[key, value] : values.all())
		post(key, value);
}

void Ui::post(const std::string &key, const Json::Value &value)
{
	Json::Value message;
	message["kind"] = "ui";
	message["key"] = key;
	message["value"] = value;
	m_opts.shell.send(message);
}

void Ui::send(const Json::Value &intent)
{
	if (!intent["name"].isString())
		err::fail(shell::errors::BadIntent, { .detail = "ui.send needs a string 'name'" });
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	m_opts.client->sendUiEvent(intent["name"].asString(), Json::writeString(writer, intent["payload"]));
}

} // namespace shell
