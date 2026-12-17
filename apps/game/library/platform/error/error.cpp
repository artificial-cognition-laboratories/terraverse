// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/error/error.h"
#include "library/platform/error/errors.gen.h"

namespace err {

namespace {
std::string causeOf(const std::exception_ptr &cause);
} // namespace

Error::Error(const Entry &entry, Opts opts, std::source_location where) :
	entry(&entry),
	detail(std::move(opts.detail)),
	context(std::move(opts.context)),
	where(where),
	frames(entry.expected ? Frames() : Frames::capture()),
	cause(std::move(opts.cause)),
	m_what(std::string(entry.code) + " " + headline())
{}

std::string Error::headline() const
{
	std::string out(entry->title);
	if (!detail.empty())
		out += ": " + detail;
	return out;
}

std::string Error::render() const
{
	std::string out = headline();
	if (entry->expected)
		return out;
	out = "error[" + std::string(entry->code) + "]: " + out + "\n  " + std::string(entry->description) + "\n";
	for (const auto &[key, value] : context)
		out += "  " + key + " = " + value + "\n";
	out += "  at " + std::string(where.file_name()) + ":" + std::to_string(where.line()) + " (" +
		where.function_name() + ")\n";
	if (cause)
		out += "  caused by: " + causeOf(cause) + "\n";
	if (!Frames::SUPPORTED) {
		out += "  (no backtrace: this platform has no backtrace())\n";
	} else {
		out += "  backtrace:\n";
		for (const std::string &name : frames.names())
			out += "    " + name + "\n";
	}
	return out;
}

Error make(const Entry &entry, Opts opts, std::source_location where)
{
	return Error(entry, std::move(opts), where);
}

void fail(const Entry &entry, Opts opts, std::source_location where)
{
	throw Error(entry, std::move(opts), where);
}

Error wrap(std::exception_ptr caught, std::source_location where)
{
	try {
		std::rethrow_exception(caught);
	} catch (const Error &e) {
		return e;
	} catch (const std::exception &e) {
		return Error(errors::Unknown, { .detail = e.what(), .cause = caught }, where);
	} catch (...) {
		return Error(errors::Unknown, { .detail = "something thrown that isn't an exception", .cause = caught }, where);
	}
}

namespace {

std::string causeOf(const std::exception_ptr &cause)
{
	try {
		std::rethrow_exception(cause);
	} catch (const Error &e) {
		return e.render();
	} catch (const std::exception &e) {
		return e.what();
	} catch (...) {
		return "something thrown that isn't an exception";
	}
}

} // namespace

} // namespace err
