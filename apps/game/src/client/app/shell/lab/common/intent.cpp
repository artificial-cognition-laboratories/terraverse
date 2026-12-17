// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/common/intent.h"
#include "src/client/app/shell/bridge/refused.h"
#include <stdexcept>

namespace lab::intent {

std::string text(const Json::Value &intent, const char *field)
{
	if (!intent[field].isString())
		throw std::invalid_argument(std::string("missing text field '") + field + "'");
	return intent[field].asString();
}

double number(const Json::Value &intent, const char *field)
{
	if (!intent[field].isNumeric())
		throw std::invalid_argument(std::string("missing number '") + field + "'");
	return intent[field].asDouble();
}

uint32_t whole(const Json::Value &intent, const char *field)
{
	if (!intent[field].isUInt())
		throw std::invalid_argument(std::string("missing whole number '") + field + "'");
	return intent[field].asUInt();
}

Json::Value refusing(const std::function<Json::Value()> &move)
{
	try {
		return move();
	} catch (const std::invalid_argument &e) {
		throw shell::Refused(e.what());
	} catch (const std::runtime_error &e) {
		// (a specimen that isn't one, a file that can't be written: the page says so, the lab carries on)
		throw shell::Refused(e.what());
	}
}

} // namespace lab::intent
