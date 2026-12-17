// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Error::json, apart from error.cpp so what never sends one (terragen's standalone tools) needn't link jsoncpp
#include "library/platform/error/error.h"

#include <json/json.h>

namespace err {

namespace {
Json::Value causeOf(const std::exception_ptr &cause);
} // namespace

Json::Value Error::json() const
{
	Json::Value out(Json::objectValue);
	out["code"] = std::string(entry->code);
	out["key"] = std::string(entry->key);
	out["title"] = std::string(entry->title);
	out["description"] = std::string(entry->description);
	out["source"] = std::string(name(entry->source));
	out["severity"] = std::string(name(entry->severity));
	out["expected"] = entry->expected;
	out["detail"] = detail;
	Json::Value ctx(Json::objectValue);
	for (const auto &[key, value] : context)
		ctx[key] = value;
	out["context"] = ctx;
	// (an expected one carries no internals: no place in the code, no cause, no backtrace)
	if (entry->expected)
		return out;
	Json::Value at(Json::objectValue);
	at["file"] = where.file_name();
	at["line"] = where.line();
	at["function"] = where.function_name();
	out["where"] = at;
	if (cause)
		out["cause"] = causeOf(cause);
	Json::Value names(Json::arrayValue);
	for (const std::string &name : frames.names())
		names.append(name);
	out["frames"] = names;
	return out;
}

namespace {

Json::Value causeOf(const std::exception_ptr &cause)
{
	try {
		std::rethrow_exception(cause);
	} catch (const Error &e) {
		return e.json();
	} catch (const std::exception &e) {
		Json::Value out(Json::objectValue);
		out["detail"] = e.what();
		return out;
	} catch (...) {
		Json::Value out(Json::objectValue);
		out["detail"] = "something thrown that isn't an exception";
		return out;
	}
}

} // namespace

} // namespace err
