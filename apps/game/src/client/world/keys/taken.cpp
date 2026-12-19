// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/keys/taken.h"
#include "src/client/app/shell/host/ui.h"
#include "src/client/world/session/client.h"
#include <json/json.h>

namespace keys {

bool Taken::pressed(const std::string &key)
{
	if (!m_opts.ui.has("keys") || !m_opts.ui.get("keys").isMember(key))
		return false;
	Json::Value payload;
	payload["key"] = key;
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	m_opts.client->sendUiEvent("key", Json::writeString(writer, payload));
	return true;
}

} // namespace keys
