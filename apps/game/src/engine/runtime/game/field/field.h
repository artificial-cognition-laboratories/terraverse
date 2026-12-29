// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/engine/runtime/game/crops/crops.h"
#include <json/json.h>
#include "src/engine/build/define/items/inventory.h"
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

class PlayerSAO;
namespace engine { struct World; }

namespace field {

/*
	The quarter grid's plants worked (sprint 171): a spot's plant broken,
	what it gives falling where it stood, or a seed sown in an empty spot.
	The server's word: the client asks (TOSERVER_SPOT), nothing predicted,
	and the plot's change goes to every client near (MEET_PLOT). What grows
	is crops.json's (crops::Crops); its sprites and items are registered here.
*/
class Field
{
public:
	// From crops.json: its sprites' blocks and its items registered. Throws std::invalid_argument saying what's wrong.
	static std::unique_ptr<Field> boot(engine::World &world, const Json::Value &table);
	// Once every block's registered: each stage's sprite looked up
	void resolve(engine::World &world);

	const crops::Crops &crops() const { return m_crops; }

	// What a player asks of a spot of the ground node p: in reach, with what they hold; a refusal's shown them.
	// Tilling (a hoe held) and sowing work the cell `cells` spots across round it (1, 2 or 4: the size they've chosen,
	// Tab: a quarter, half or whole block, 2026-12-22)
	enum class Verb : u8 { Break = 0, Sow = 1, Till = 2 };
	// Whether they work it free (creative) or by spending the seed. A refusal comes back as the reason, for the
	// server to tell them.
	enum class Mode : u8 { Survival, Creative };
	struct Ask
	{
		v3s16 p;
		int spot = 0;
		Verb verb = Verb::Break;
		int cells = 1;
		Mode mode = Mode::Survival;
	};
	std::optional<std::string> ask(engine::World &world, PlayerSAO &who, const Ask &a);

	// The plants in the cell `cells` across round a spot of the ground node p broken (clearing.h), what they give
	// falling there; none if the cell's empty
	std::optional<std::vector<ItemStack>> broken(engine::World &world, v3s16 p, int spot, int cells = 1);
	// The cell `cells` across round a spot of the ground node p sown with what `seed` sows, each plant in its own cell
	// of it, tilled and free, `most` at most: how many were. Throws Refused, saying why none could be
	int sow(engine::World &world, v3s16 p, int spot, int cells, const std::string &seed, int most);
	// The cell `cells` across round a spot of the ground node p tilled, what grew there broken. Throws Refused
	void till(engine::World &world, v3s16 p, int spot, int cells);

	struct Refused : std::runtime_error
	{
		using std::runtime_error::runtime_error;
	};

	// What's ripe or wild within `sweep` blocks of the ground node p mown (a sickle's, a scythe's: sprint 204), up a
	// step or down one; what's still growing left
	void mow(engine::World &world, v3s16 p, int sweep);

private:
	// What plants broken at p give, falling where they stood
	std::vector<ItemStack> give(engine::World &world, v3s16 p, const std::vector<plot::Spot> &plants) const;
	// Whether seed takes in the ground node p, with room over it; throws Refused saying why not
	void takes(engine::World &world, v3s16 p) const;
	explicit Field(crops::Crops crops, std::vector<std::string> sown_on) :
		m_crops(std::move(crops)), m_sown_on(std::move(sown_on)) {}

	crops::Crops m_crops;
	std::vector<std::string> m_sown_on; // the groups of ground a seed takes in
};

} // namespace field
