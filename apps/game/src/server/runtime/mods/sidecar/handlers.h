// What the engine answers mods with: a handler for each call, by its id (ops.h). Each noun of
// the API (server/game/modapi) hands over its own; the sidecar only looks them up.
#pragma once

#include "src/server/runtime/mods/sidecar/ops.h"
#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes.h"
#include <functional>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace sidecar {

namespace mp { class Value; class Writer; }

// A call's arguments, by position. Each read throws mp::Error naming the call and what it
// expected: terra generates both sides, so a wrong shape is a bug in terra.
class Args {
public:
	Args(Call call, const std::vector<mp::Value> &values);

	size_t size() const;
	const mp::Value &at(size_t i) const;
	std::string string(size_t i) const;
	double number(size_t i) const;
	s64 integer(size_t i) const;
	bool boolean(size_t i) const;
	// Three numbers from i on: a position in blocks.
	v3f vec(size_t i) const;
	bool nil(size_t i) const;

private:
	Call m_call;
	const std::vector<mp::Value> &m_values;  // past the call's id
};

// What a call answers, written into the reply.
using Answer = std::function<void(mp::Writer &)>;
using Handler = std::function<Answer(const Args &)>;
using Entries = std::vector<std::pair<Call, Handler>>;

// An expected no, with a code the mod API names (apps/cli/src/errors): WRONG_WORLD,
// AREA_TOO_LARGE. The mod catches it as that error; it's never the sidecar's fault.
struct Refusal : std::runtime_error {
	Refusal(std::string code, const std::string &detail) :
		std::runtime_error(detail), code(std::move(code)) {}
	std::string code;
};

class Handlers {
public:
	// Every noun's entries. A call handled twice is a bug: it asserts.
	Handlers(std::initializer_list<Entries> nouns);

	// The handler for a call, or nullptr for one nobody handles (a newer terra).
	const Handler *find(Call call) const;

private:
	std::unordered_map<u16, Handler> m_handlers;
};

// Answers most handlers share.
namespace answers {
Answer none();
Answer boolean(bool b);
Answer string(std::string s);
Answer number(double d);
Answer vec(const std::optional<v3f> &at);  // [x, y, z], or nil
Answer strings(std::vector<std::string> list);
} // namespace answers

} // namespace sidecar
