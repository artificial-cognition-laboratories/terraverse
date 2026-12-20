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

	// What a player asks of a spot of the ground node p: in reach, with what they hold; a refusal's shown them
	enum class Verb : u8 { Break = 0, Sow = 1 };
	// Whether they work it free (creative) or by spending the seed. A refusal comes back as the reason, for the
	// server to tell them.
	enum class Mode : u8 { Survival, Creative };
	std::optional<std::string> ask(engine::World &world, PlayerSAO &who, v3s16 p, int spot, Verb verb, Mode mode);

	// The plant in a spot of the ground node p broken, what it gives falling there; none if the spot's empty
	std::optional<std::vector<ItemStack>> broken(engine::World &world, v3s16 p, int spot);
	// A spot of the ground node p sown with what `seed` sows. Throws Refused, saying why it can't be
	void sow(engine::World &world, v3s16 p, int spot, const std::string &seed);

	struct Refused : std::runtime_error
	{
		using std::runtime_error::runtime_error;
	};

private:
	explicit Field(crops::Crops crops, std::vector<std::string> sown_on) :
		m_crops(std::move(crops)), m_sown_on(std::move(sown_on)) {}

	crops::Crops m_crops;
	std::vector<std::string> m_sown_on; // the groups of ground a seed takes in
};

} // namespace field
