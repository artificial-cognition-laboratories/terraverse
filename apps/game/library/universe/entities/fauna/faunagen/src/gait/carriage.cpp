// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/gait/carriage.h"
#include "library/universe/entities/fauna/faunagen/src/gait/carry/biped.h"
#include "library/universe/entities/fauna/faunagen/src/gait/carry/bird.h"
#include "library/universe/entities/fauna/faunagen/src/gait/carry/quadruped.h"

namespace fauna {

namespace {
template <class T>
std::unique_ptr<Carriage> make(const Rig &rig)
{
	return std::make_unique<T>(typename T::Opts{ /* rig */ rig });
}

// Each plan's carriage, in Plan's order.
constexpr std::unique_ptr<Carriage> (*CARRIAGES[])(const Rig &) = {
	make<carry::Quadruped>, // Quadruped
	make<carry::Bird>,      // Bird
	make<carry::Biped>,     // Biped
};
static_assert(sizeof(CARRIAGES) / sizeof(CARRIAGES[0]) == size_t(Plan::Biped) + 1, "a carriage for every plan");
} // namespace

std::unique_ptr<Carriage> carriage(const Rig &rig)
{
	return CARRIAGES[size_t(rig.plan)](rig);
}

} // namespace fauna
