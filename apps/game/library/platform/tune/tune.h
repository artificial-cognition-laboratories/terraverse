// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/fixed/fixed.h"
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <string_view>

/*
	A library's tuning (planning/sprint-172-terragen-lab.md): the constants a
	person tunes by eye, declared once in the library's tuning.json and
	generated into a struct of shipped values and a table of knobs
	(apps/game/scripts/gen/tuning.ts). The library reads the struct it's
	given; a lab reads and sets the table. Header-only: no target of its own,
	and nothing here but what every library's table shares.

	A value is written as a person would: an integer, a decimal or a ratio
	(`3`, `0.8`, `1/160`). A fixed one is worked out as ratio() works it
	(truncated, in library/platform/fixed: namespace terragen, as it stands), so moving a constant into a table changes no bit of it.
*/
namespace tune {

enum class Kind : uint8_t { Fix, Int };

// One knob of `Tuning`, made by the generator. Its value lives in a Tuning
// (read and write reach the field); what's here is what's shipped and how a
// lab shows it.
template <class Tuning, class Tier>
struct Knob
{
	const char *name; // group.knob
	Kind kind;
	Tier tier;        // what a change to it makes again
	const char *value, *min, *max; // as written in tuning.json
	const char *unit, *why;
	const int32_t &(*read)(const Tuning &);
	int32_t &(*write)(Tuning &);
};

// A value as written, as the field holds it. Throws std::invalid_argument for
// text that isn't one (the lab's seam: what a person typed).
inline int32_t parse(std::string_view text, Kind kind)
{
	const auto bad = [&](const char *why) { return std::invalid_argument("tune: \"" + std::string(text) + "\" " + why); };
	// an integer, from text[at..end): sign and digits, nothing else
	const auto integer = [&](std::string_view s) {
		bool negative = !s.empty() && s[0] == '-';
		if (negative)
			s.remove_prefix(1);
		if (s.empty() || s.size() > 12)
			throw bad("isn't a number");
		int64_t n = 0;
		for (char c : s) {
			if (c < '0' || c > '9')
				throw bad("isn't a number");
			n = n * 10 + (c - '0');
		}
		return negative ? -n : n;
	};
	const auto fits = [&](int64_t v) {
		if (v < INT32_MIN || v > INT32_MAX)
			throw bad("is out of range");
		return (int32_t)v;
	};
	if (kind == Kind::Int)
		return fits(integer(text));
	if (const size_t slash = text.find('/'); slash != std::string_view::npos) {
		const int64_t b = integer(text.substr(slash + 1));
		if (b == 0)
			throw bad("divides by nothing");
		return fits(integer(text.substr(0, slash)) * terragen::ONE / b);
	}
	if (const size_t dot = text.find('.'); dot != std::string_view::npos) {
		const std::string_view whole = text.substr(0, dot), part = text.substr(dot + 1);
		if (part.empty() || part.size() > 9 || part[0] == '-')
			throw bad("isn't a number");
		int64_t denominator = 1;
		for (size_t i = 0; i < part.size(); i++)
			denominator *= 10;
		const bool negative = !whole.empty() && whole[0] == '-';
		const int64_t w = whole.empty() || whole == "-" ? 0 : integer(whole);
		const int64_t f = integer(part);
		const int64_t n = (negative ? -1 : 1) * (std::abs(w) * denominator + f);
		return fits(n * terragen::ONE / denominator);
	}
	return fits(integer(text) * terragen::ONE);
}

// The knob called `name`, or none
template <class Tuning, class Tier, size_t N>
const Knob<Tuning, Tier> *find(const Knob<Tuning, Tier> (&knobs)[N], std::string_view name)
{
	for (const Knob<Tuning, Tier> &k : knobs)
		if (name == k.name)
			return &k;
	return nullptr;
}

// FNV-1a over the knobs of one tier, or all: what a cache of what they make is keyed by
template <class Tuning, class Tier, size_t N>
uint32_t hashOf(const Tuning &t, const Knob<Tuning, Tier> (&knobs)[N], const Tier *tier = nullptr)
{
	uint32_t h = 2166136261u;
	for (const Knob<Tuning, Tier> &k : knobs) {
		if (tier && k.tier != *tier)
			continue;
		const uint32_t v = (uint32_t)k.read(t);
		for (int b = 0; b < 4; b++) {
			h ^= (v >> (8 * b)) & 0xff;
			h *= 16777619u;
		}
	}
	return h;
}

// Whether two tunings agree on one tier's knobs, or all
template <class Tuning, class Tier, size_t N>
bool same(const Tuning &a, const Tuning &b, const Knob<Tuning, Tier> (&knobs)[N], const Tier *tier = nullptr)
{
	for (const Knob<Tuning, Tier> &k : knobs)
		if ((!tier || k.tier == *tier) && k.read(a) != k.read(b))
			return false;
	return true;
}

} // namespace tune
