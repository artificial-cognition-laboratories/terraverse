// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/bullets.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/game/arms/bursts.h"
#include "src/engine/runtime/game/effects/played.h"
#include "src/engine/runtime/game/kinds/kinds.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include <algorithm>

namespace arms {

namespace {
constexpr float CLEAR = 0.3f; // m out of the muzzle it's first seen: clear of the flash
constexpr float SHORT = 0.15f; // nodes back from what it struck something's left, or goes off
constexpr float WHOLE = 0.7f;  // how often an arrow's whole after it lands
constexpr float STURDY = 0.1f; // kg: what's this heavy never breaks (a throwing axe, a spear)
}

void Bullets::fly(v3f from, const Shots::Hit &hit, const Gun &gun, u16 by)
{
	const v3f way = hit.at - from;
	const float length = way.getLength(), speed = std::min(gun.shot.speed, SEEN);
	Flying f{ .id = 0, .left = length / speed, .hit = hit, .shot = gun.shot, .by = by, .impact = gun.impact_effect, .bursts = gun.bursts,
		.sticks = gun.sticks ? std::optional(gun.round) : std::nullopt };
	if (gun.tracer_effect && o.played && length > CLEAR * 2) {
		const v3f along = way / length; // (straight to where it landed: over a lob's fall, its chord)
		f.id = o.played->play({ .name = *gun.tracer_effect, .at = from + along * CLEAR, .dir = along, .velocity = along * speed });
	}
	m_flying.push_back(std::move(f));
}

void Bullets::flash(const std::string &effect, uint16_t object)
{
	if (!o.played)
		return;
	const uint32_t id = o.played->play({ .name = effect, .at = v3f(0, 0, 0), .dir = v3f(0, 0, 1), .object = object });
	m_flashing.push_back({ .id = id, .left = FLASHES });
}

void Bullets::step(float dtime)
{
	for (Flashing &f : m_flashing)
		if ((f.left -= dtime) <= 0)
			o.played->stop(f.id);
	std::erase_if(m_flashing, [](const Flashing &f) { return f.left <= 0; });
	for (Flying &f : m_flying)
		f.left -= dtime;
	const auto there = std::stable_partition(m_flying.begin(), m_flying.end(), [](const Flying &f) { return f.left > 0; });
	// (moved out first: landing may harm, and so call back into the world, before this list's put right)
	std::vector<Flying> arrived(std::make_move_iterator(there), std::make_move_iterator(m_flying.end()));
	m_flying.erase(there, m_flying.end());
	for (const Flying &f : arrived) {
		if (f.id)
			o.played->stop(f.id);
		land(f);
	}
}

void Bullets::land(const Flying &f)
{
	// whoever fired it, if they're still here (it's theirs: they're credited, and it never hits them)
	ServerActiveObject *by = f.by ? o.world.env->getActiveObject(f.by) : nullptr;
	o.shots.land(f.hit, f.shot, by);
	// thrown back out of what it hit, the way it came
	if (f.impact && o.played && f.hit.ended != Shots::Ended::Spent)
		o.played->play({ .name = *f.impact, .at = f.hit.at, .dir = -f.hit.dir });
	if (f.bursts) // (just short of what it hit, so it isn't inside it)
		o.bursts.release(*f.bursts, f.hit.at - f.hit.dir * SHORT, f.by);
	if (f.sticks && (f.shot.mass >= STURDY || std::uniform_real_distribution<float>(0, 1)(m_random) < WHOLE))
		spawnItem(*o.world.env, f.hit.at - f.hit.dir * SHORT, ItemStack(*f.sticks, 1, 0, o.world.items.get()));
}

} // namespace arms
