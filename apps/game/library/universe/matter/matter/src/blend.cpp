// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/matter/src/blend.h"
#include "library/universe/matter/matter/src/matter.h"
#include <array>
#include <cmath>

namespace matter::blends {

namespace {

constexpr std::array KINDS{ "rock", "sediment", "soil", "clay", "organic", "ceramic", "binder", "glass", "metal" };

// What each kind must carry
struct Needs
{
	bool grain, crumbles, origin;
};
constexpr Needs NEEDS[] = {
	{ true, true, true },    // rock
	{ true, true, true },    // sediment
	{ true, false, false },  // soil
	{ true, false, false },  // clay
	{ false, false, false }, // organic
	{ false, false, false }, // ceramic
	{ false, false, false }, // binder
	{ false, false, false }, // glass
	{ false, false, false }, // metal
};

size_t indexOf(const std::vector<Substance> &substances, const std::string &id, const std::string &where);

} // namespace

std::vector<Blend> read(const Json::Value &table, const std::vector<Substance> &substances)
{
	if (!table["blends"].isArray())
		throw MatterError("blends.json needs \"blends\"");
	std::vector<Blend> out;
	for (const Json::Value &b : table["blends"]) {
		const std::string where = "blend " + b["id"].asString();
		Blend x;
		x.id = b["id"].asString();
		x.name = b["name"].asString();
		const std::optional<BlendKind> kind = kindOf(b["kind"].asString());
		if (x.id.empty() || x.name.empty() || !kind)
			throw MatterError(where + ": needs an id, a name and a kind (rock, sediment, soil, clay, organic, ceramic, binder, glass, metal)");
		x.kind = *kind;
		const Needs needs = NEEDS[(size_t)x.kind];
		double total = 0;
		for (const std::string &id : b["parts"].getMemberNames()) {
			const double share = b["parts"][id].asDouble();
			if (share <= 0)
				throw MatterError(where + ": " + id + " share must be positive");
			x.parts.push_back({ indexOf(substances, id, where), share });
			total += share;
		}
		if (x.parts.empty() || std::fabs(total - 1) > 1e-6)
			throw MatterError(where + ": its parts' shares add up to " + std::to_string(total) + ", not 1");
		x.origin = b.get("origin", "").asString();
		x.grain = b.get("grain", 0).asDouble();
		x.crumbles = b.get("crumbles", 0).asDouble();
		x.strength = b.get("strength", 0).asDouble();
		if (x.strength < 0 || (x.kind == BlendKind::Rock && x.strength == 0))
			throw MatterError(where + ": a rock needs its strength (MPa to crush it)");
		if ((needs.origin && x.origin.empty()) || (needs.grain && x.grain <= 0) || (needs.crumbles && x.crumbles <= 0))
			throw MatterError(where + ": a " + KINDS[(size_t)x.kind] + " needs "
					+ (needs.crumbles ? "an origin, a grain (mm) and how fast it crumbles" : "a grain (mm)"));
		out.push_back(std::move(x));
	}
	return out;
}

const char *name(BlendKind kind) { return KINDS[(size_t)kind]; }

std::optional<BlendKind> kindOf(const std::string &n)
{
	for (size_t i = 0; i < KINDS.size(); i++)
		if (n == KINDS[i])
			return (BlendKind)i;
	return std::nullopt;
}

namespace {

size_t indexOf(const std::vector<Substance> &substances, const std::string &id, const std::string &where)
{
	for (size_t i = 0; i < substances.size(); i++)
		if (substances[i].id == id)
			return i;
	throw MatterError(where + ": no substance \"" + id + "\"");
}

} // namespace

} // namespace matter::blends
