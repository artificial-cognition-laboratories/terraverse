// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/arms.h"

#include "src/engine/runtime/game/people.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/game/effects/played.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/build/define/items/itemdef.h"

namespace arms {

std::unique_ptr<Arms> Arms::boot(Opts o)
{
	const IItemDefManager *idef = o.world.items.get();
	for (const auto &[item, gun] : o.table.guns)
		if (!idef->isKnown(gun.round))
			throw BaseException("arms: " + item + " is loaded with " + gun.round + ", which isn't an item");
	for (const auto &[item, spout] : o.table.spouts)
		if (!Spouts::made(serverMatter(o.world).table, spout.matter))
			throw BaseException("arms: " + item + " pours " + spout.matter + ", which isn't a substance or a rock (assets/matter)");
	const auto declared = [&](const std::string &item, const std::optional<std::string> &effect) {
		if (effect && (!o.played || !o.played->has(*effect)))
			throw BaseException("arms: " + item + " plays " + *effect + ", which no mod declared (content.effects)");
	};
	for (const auto &[item, gun] : o.table.guns) {
		for (const auto *e : { &gun.muzzle_effect, &gun.tracer_effect, &gun.impact_effect })
			declared(item, *e);
		if (gun.bursts)
			declared(item, gun.bursts->effect);
	}
	for (const auto &[item, grenade] : o.table.grenades)
		declared(item, grenade.burst.effect);
	for (const auto &[item, spout] : o.table.spouts)
		if (spout.effect && (!o.played || !o.played->has(*spout.effect)))
			throw BaseException("arms: " + item + "'s drops play " + *spout.effect + ", which no mod declared (content.effects)");
	const std::string file = o.world.folder + DIR_DELIM "charges.json";
	Charges::Opts charged{ file, Charges::read(file) };
	return std::unique_ptr<Arms>(new Arms(o.world, std::move(o.table), std::move(charged), o.played));
}

Arms::Arms(engine::World &world, Table t, Charges::Opts charged, effects_played::Played *played) :
	table(std::move(t)),
	effects({ .world = world }),
	shots({ .world = world, .effects = effects }),
	charges(std::move(charged)),
	blasts({ .world = world, .table = table, .charges = charges, .effects = effects }),
	bursts({ .world = world, .blasts = blasts, .shots = shots, .effects = effects, .played = played }),
	bullets({ .world = world, .shots = shots, .played = played, .bursts = bursts }),
	guns({ .world = world, .table = table, .shots = shots, .bullets = bullets, .effects = effects }),
	throws({ .world = world, .table = table, .bursts = bursts }),
	detonators({ .world = world, .table = table, .charges = charges, .bursts = bursts }),
	spouts({ .world = world, .table = table, .played = played }),
	requests({ .guns = guns, .throws = throws, .detonators = detonators, .spouts = spouts })
{}

} // namespace arms
