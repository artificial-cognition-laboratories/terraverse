// Terraverse: a creature's temper (sprint 179): how it meets what's about it. A species' is the mod's
// (CreatureDef.temper); what each does is this table, read by the creature's every decision.
#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace creatures {

enum class Temper : uint8_t
{
	Calm,    // wanders; hurt, it carries on
	Shy,     // wanders; hurt, it runs from what hurt it
	Defensive, // wanders; hurt, it turns on what hurt it
	Hostile, // goes after a player it sees, and strikes within reach; hurt, it turns on what hurt it
	Count,
};

struct TemperRow
{
	Temper temper;
	const char *id;  // as a species names it
	bool flees;      // hurt, it runs
	bool fights;     // hurt, it goes after what hurt it
	float sees;      // m: how far it notices a player (0: never)
	float chase;     // of its top speed, how fast it goes after one
	float remembers; // s: how long it keeps after one out of sight
	float every;     // s: at most a blow this often
};

// clang-format off
constexpr TemperRow TEMPERS[] = {
	{ Temper::Calm,    "calm",    false, false, 0,  0,    0, 0 },
	{ Temper::Shy,     "shy",     true,  false, 0,  0,    0, 0 },
	{ Temper::Defensive, "defensive", false, true, 0, 0.9f, 5, 1.4f },
	{ Temper::Hostile, "hostile", false, true,  16, 0.9f, 5, 1.4f },
};
// clang-format on
static_assert(sizeof(TEMPERS) / sizeof(TEMPERS[0]) == size_t(Temper::Count), "a row for every temper");

inline const TemperRow &temperRow(Temper t)
{
	return TEMPERS[size_t(t)];
}

// A temper by its id; none for one there isn't.
inline std::optional<Temper> temperNamed(const std::string &id)
{
	for (const TemperRow &row : TEMPERS)
		if (id == row.id)
			return row.temper;
	return std::nullopt;
}

} // namespace creatures
