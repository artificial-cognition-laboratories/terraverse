// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/session/ui_values.h"
#include "src/client/world/session/client.h"
#include "src/engine/platform/base/exceptions.h"
#include <sstream>

std::vector<std::pair<std::string, Json::Value>> UiValues::take(Client &client)
{
	std::vector<std::pair<std::string, Json::Value>> arrived;
	for (const auto &[key, text] : client.takeUiValues()) {
		Json::Value value;
		std::string errors;
		std::istringstream in(text);
		if (!Json::parseFromStream(Json::CharReaderBuilder(), in, &value, &errors))
			throw BaseException("the server sent UI value '" + key + "' that isn't JSON: " + errors);
		if (value.isNull())
			m_values.erase(key);
		else
			m_values[key] = value;
		arrived.emplace_back(key, std::move(value));
	}
	return arrived;
}

const Json::Value &UiValues::get(const std::string &key) const
{
	static const Json::Value null;
	const auto it = m_values.find(key);
	return it == m_values.end() ? null : it->second;
}
