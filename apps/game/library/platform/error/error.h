// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The door to the game's structured errors (README.md): every failure named by a catalogue's entry,
// made with fail() or make(), carried as a value, and reported by the catch that owns it. No sink, no
// global: making one has no side effect.
#pragma once

#include "library/platform/error/src/entry.h"
#include "library/platform/error/src/frames.h"

#include <exception>
#include <source_location>
#include <string>
#include <utility>
#include <vector>

// C++23's std::expected replaces it by a rename (tl::expected → std::expected, tl::unexpected → std::unexpected)
#include <tl/expected.hpp>

namespace Json {
class Value;
}

namespace err {

// What a failure was about, in order: ("world", "Earth"), ("path", "/tmp/x")
using Context = std::vector<std::pair<std::string, std::string>>;

struct Opts
{
	// this occurrence, where the title says the kind: "a world called \"Earth\" already exists"
	std::string detail = {};
	Context context = {};
	// what it came from, when it was caught and passed on
	std::exception_ptr cause = {};
};

class Error : public std::exception
{
public:
	Error(const Entry &entry, Opts opts, std::source_location where);

	const Entry *entry; // (a pointer, so an Error copies and moves: Result holds it by value)
	std::string detail;
	Context context;
	std::source_location where;
	Frames frames; // only when the entry isn't expected: an expected one has no internals to show
	std::exception_ptr cause;

	bool is(const Entry &e) const { return entry == &e; }
	// "TERRA-SHELL-001 Title: detail"
	const char *what() const noexcept override { return m_what.c_str(); }
	// "Title: detail": what a player is told (chat, a notice)
	std::string headline() const;
	// what a person reads: the headline (and detail), then, unless expected, the description, the
	// context, where it was made, its cause and its backtrace. For the log and stderr.
	std::string render() const;
	// the same as data, for the bridge, the wire and the sidecar (json.cpp: only what writes it links jsoncpp)
	Json::Value json() const;

private:
	std::string m_what;
};

Error make(const Entry &entry, Opts opts = {}, std::source_location where = std::source_location::current());
[[noreturn]] void fail(const Entry &entry, Opts opts = {}, std::source_location where = std::source_location::current());
// A caught exception as an Error: a coded one comes back as it was; anything else is UNKNOWN (TERRA-ERROR-001),
// its what() the detail and it the cause
Error wrap(std::exception_ptr caught, std::source_location where = std::source_location::current());

template <class T>
using Result = tl::expected<T, Error>;
// a Result's failure: `return err::Failed(err::make(...))`
using Failed = tl::unexpected<Error>;

} // namespace err
