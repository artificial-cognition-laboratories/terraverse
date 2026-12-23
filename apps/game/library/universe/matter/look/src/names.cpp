// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/look/look.h"
#include <array>
#include <string_view>

// Each kind's name as the tables write it: one table each, read both ways
namespace look {

namespace {

constexpr std::array LUSTRES{ "dull", "earthy", "vitreous", "resinous", "pearly", "waxy", "metallic", "adamantine" };
constexpr std::array HABITS{ "grain", "crystal", "cube", "hexagon", "flake", "vein", "band", "nodule", "speck" };
constexpr std::array FABRICS{ "massive", "banded", "foliated", "clastic", "glassy", "loose", "fibrous", "fired", "metal", "clear", "vesicular" };
constexpr std::array GROWTHS{ "blades", "tufts", "patches", "powder", "crystals" };

template <class E, size_t N>
std::optional<E> find(const std::array<const char *, N> &names, const std::string &name)
{
	for (size_t i = 0; i < N; i++)
		if (name == names[i])
			return (E)i;
	return std::nullopt;
}

} // namespace

const char *name(Lustre l) { return LUSTRES[(size_t)l]; }
const char *name(Habit h) { return HABITS[(size_t)h]; }
const char *name(Fabric f) { return FABRICS[(size_t)f]; }
const char *name(Growth g) { return GROWTHS[(size_t)g]; }
std::optional<Lustre> lustreOf(const std::string &n) { return find<Lustre>(LUSTRES, n); }
std::optional<Habit> habitOf(const std::string &n) { return find<Habit>(HABITS, n); }
std::optional<Fabric> fabricOf(const std::string &n) { return find<Fabric>(FABRICS, n); }
std::optional<Growth> growthOf(const std::string &n) { return find<Growth>(GROWTHS, n); }

} // namespace look
